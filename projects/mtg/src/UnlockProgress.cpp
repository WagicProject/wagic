#include "PrecompiledHeader.h"
#include "MenuSound.h"
#include "TranslateKeys.h"

#include "UnlockProgress.h"
#include "AIPlayer.h"
#include "BoosterOpening.h"
#include "DeckManager.h"
#include "DeckMetaData.h"
#include "GameOptions.h"
#include "MTGDeck.h"
#include "PanelLook.h"
#include "Player.h"
#include "WResourceManager.h"

namespace
{
    const char * const kProgressFile = "unlock_progress.txt";

    bool isLocked(int setId)
    {
        return 1 != options[Options::optionSet(setId)].number;
    }

    void unlockSet(int setId)
    {
        GameOptionAward * award = dynamic_cast<GameOptionAward*> (&options[Options::optionSet(setId)]);
        if (award)
            award->giveAward();
        options.save();
    }

    //A thin gold line that fills, as on the loading screen
    void renderBar(float x, float y, float width, int have, int outOf)
    {
        JRenderer * r = JRenderer::GetInstance();
        float part = outOf > 0 ? (float) have / outOf : 0;
        if (part > 1) part = 1;
        r->FillRect(x, y + 1, width, 1, SCREEN_COLOR(120, 214, 178, 96));
        if (part > 0)
            r->FillRect(x, y, width * part, 3, SCREEN_COLOR(255, 214, 178, 96));
    }
}

void UnlockProgress::load(int& wins, int& points)
{
    wins = 0;
    points = 0;
    std::string contents;
    if (!JFileSystem::GetInstance()->readIntoString(options.profileFile(kProgressFile), contents))
        return;
    std::stringstream stream(contents);
    std::string name;
    int value = 0;
    while (stream >> name >> value)
    {
        if (name == "wins") wins = value;
        else if (name == "points") points = value;
    }
    if (wins < 0) wins = 0;
    if (wins > kWinsPerChallenger) wins = kWinsPerChallenger;
    if (points < 0) points = 0;
}

void UnlockProgress::save(int wins, int points)
{
    std::ofstream file;
    if (JFileSystem::GetInstance()->openForWrite(file, options.profileFile(kProgressFile)))
    {
        file << "wins " << wins << "\n" << "points " << points << "\n";
        file.close();
    }
}

//The first opponent the player does not have yet, among those that can be met in this kind of game
int UnlockProgress::nextLockedDeck(GameType type)
{
    int total = AIPlayer::getTotalAIDecks();
    for (int number = options[Options::AIDECKS_UNLOCKED].number + 1; number <= total; ++number)
    {
        std::ostringstream filename;
        filename << "ai/baka/deck" << number << ".txt";
        DeckMetaData * meta = DeckManager::GetInstance()->getDeckMetaDataByFilename(filename.str(), true);
        if (!meta)
            return 0;
        if (meta->isCommanderDeck() == (type == GAME_TYPE_COMMANDER))
            return number;
    }
    return 0;
}

int UnlockProgress::challenger(GameType type)
{
    int wins, points;
    load(wins, points);
    return wins >= kWinsPerChallenger ? nextLockedDeck(type) : 0;
}

int UnlockProgress::points()
{
    int wins, points;
    load(wins, points);
    return points;
}

std::vector<int> UnlockProgress::lockedSets()
{
    std::vector<int> result;
    for (int i = 0; i < setlist.size(); ++i)
        if (isLocked(i))
            result.push_back(i);
    return result;
}

bool UnlockProgress::setChoiceDue()
{
    int wins, points;
    load(wins, points);
    return points >= kPointsPerSet && lockedSets().size();
}

void UnlockProgress::setChosen(int setId)
{
    int wins, points;
    load(wins, points);
    points -= kPointsPerSet;
    if (points < 0) points = 0;
    save(wins, points);
    unlockSet(setId);
}

//The locked set that most of the spells of this opponent come from gets unlocked. Returns its id + 1, 0 if there is none
int UnlockProgress::unlockSetOfDeck(Player * opponent)
{
    MTGAllCards * allCards = MTGCollection();
    MTGDeck * deck = NEW MTGDeck(opponent->deckFile, allCards);
    map<int, int> perSet;
    for (map<int, int>::iterator it = deck->cards.begin(); it != deck->cards.end(); ++it)
    {
        MTGCard * card = allCards->getCardById(it->first);
        if (!card || !card->data || card->data->isLand())
            continue;
        if (card->setId >= 0 && card->setId < setlist.size() && isLocked(card->setId))
            perSet[card->setId] += it->second;
    }
    SAFE_DELETE(deck);

    int best = -1, most = 0;
    for (map<int, int>::iterator it = perSet.begin(); it != perSet.end(); ++it)
    {
        if (it->second > most)
        {
            most = it->second;
            best = it->first;
        }
    }
    if (best < 0)
        return 0;
    unlockSet(best);
    return best + 1;
}

UnlockProgress::Result UnlockProgress::duelEnded(bool won, Player * opponent, GameType type)
{
    Result result;
    if (!opponent || !opponent->isAI())
        return result;
    result.counted = true;

    int wins, points;
    load(wins, points);
    points += won ? kPointsForWin : kPointsForLoss;

    if (won)
    {
        int waiting = wins >= kWinsPerChallenger ? nextLockedDeck(type) : 0;
        AIPlayer * ai = dynamic_cast<AIPlayer*> (opponent);
        if (waiting && ai && ai->deckId == waiting)
        {
            //the challenger is beaten: they join the opponents, and the count starts again
            wins = 0;
            options[Options::AIDECKS_UNLOCKED].number = waiting;
            options.save();
            result.unlockedDeck = waiting;
            result.unlockedDeckName = opponent->deckName;
            int set = unlockSetOfDeck(opponent);
            MTGSetInfo * info = set ? setlist.getInfo(set - 1) : NULL;
            if (info)
            {
                result.unlockedSet = set - 1;
                result.unlockedSetName = info->getName();
            }
        }
        else if (wins < kWinsPerChallenger)
        {
            wins++;
            if (wins == kWinsPerChallenger)
                result.challenger = nextLockedDeck(type);
        }
    }

    save(wins, points);
    result.wins = wins;
    result.points = points;
    return result;
}

void UnlockProgress::renderProgress(const Result& result, float x, float y)
{
    if (!result.counted)
        return;
    const float width = 150;
    char buffer[128];

    int points = result.points > kPointsPerSet ? (int) kPointsPerSet : result.points;
    if (result.points >= kPointsPerSet)
        sprintf(buffer, "%s", _("New set: ready").c_str());
    else
        sprintf(buffer, _("New set: %i of %i").c_str(), points, (int) kPointsPerSet);
    PanelLook::write(buffer, x, y, 0.8f, PanelLook::gold());
    renderBar(x, y + 14, width, points, kPointsPerSet);

    if (result.wins >= kWinsPerChallenger)
        sprintf(buffer, "%s", _("A challenger is waiting").c_str());
    else
        sprintf(buffer, _("Next challenger: %i of %i wins").c_str(), result.wins, (int) kWinsPerChallenger);
    PanelLook::write(buffer, x, y + 22, 0.8f, PanelLook::gold());
    renderBar(x, y + 36, width, result.wins, kWinsPerChallenger);
}

SetChooser::SetChooser() :
    mSelected(0), mTaken(false), mAge(0)
{
    std::vector<int> locked = UnlockProgress::lockedSets();
    if (options[Options::AIDECKS_UNLOCKED].number <= 4 && setlist.size() - (int)locked.size() <= 2)
    {
        const char * core[] = { "8ED", "9ED", "10E", "M10", "M11" };
        for (int i = 0; i < 5 && mSets.size() < (size_t)UnlockProgress::kSetsOffered; ++i)
        {
            int id = setlist[core[i]];
            vector<int>::iterator it = find(locked.begin(), locked.end(), id);
            if (it == locked.end()) continue;
            mSets.push_back(id);
            locked.erase(it);
        }
    }
    while (locked.size() && mSets.size() < (size_t) UnlockProgress::kSetsOffered)
    {
        size_t at = WRand() % locked.size();
        mSets.push_back(locked[at]);
        locked.erase(locked.begin() + at);
    }
    for (size_t i = 0; i < mSets.size(); ++i)
    {
        MTGSetInfo * info = setlist.getInfo(mSets[i]);
        std::string picture = info ? BoosterOpening::pictureOf(info->id, false) : "";
        mPictures.push_back(picture.size() ? picture : "booster_blank.png");
    }
    mSelected = (int) (mSets.size() / 2);
}

bool SetChooser::Update(float dt)
{
    mAge += dt;
    if (mSets.empty())
        return true;
    JButton key = JGE::GetInstance()->ReadButton();
    if (mTaken)
        return key == JGE_BTN_OK || key == JGE_BTN_SEC;

    const int before = mSelected;
    if (key == JGE_BTN_LEFT && mSelected > 0)
        mSelected--;
    else if (key == JGE_BTN_RIGHT && mSelected + 1 < (int) mSets.size())
        mSelected++;
    else if (key == JGE_BTN_OK && mAge > 0.4f)
    {
        UnlockProgress::setChosen(mSets[mSelected]);
#ifdef PSP
        return true; // The duel result reveals the chosen set and plays its cue.
#else
        mTaken = true;
        if (options[Options::SFXVOLUME].number > 0)
            WResourceManager::Instance()->PlaySample("bonus.wav");
#endif
    }
    MenuSound::moved(before, mSelected, MenuSound::CARD);
    return false;
}

void SetChooser::Render()
{
    if (mSets.empty())
        return;
    JRenderer * r = JRenderer::GetInstance();
    r->FillRect(0, 0, SCREEN_WIDTH_F, SCREEN_HEIGHT_F, ARGB(250, 0, 0, 0));
    PanelLook::write(mTaken ? _("A new set for the shop") : _("Choose a new set"), PanelLook::kCenter, 10, 1.3f, PanelLook::gold(),
        JGETEXT_CENTER);

    const float kSpacing = 140;
    const float left = PanelLook::kCenter - kSpacing * (mSets.size() - 1) / 2.0f;
    for (size_t i = 0; i < mSets.size(); ++i)
    {
        bool selected = (int) i == mSelected;
        if (mTaken && !selected)
            continue;
        float x = mTaken ? PanelLook::kCenter : left + kSpacing * i;
        float height = selected ? 150.0f : 120.0f;
        JQuadPtr picture = WResourceManager::Instance()->RetrieveTempQuad(mPictures[i]);
        if (picture.get())
        {
            JQuad quad(picture->mTex, 0, 0, picture->mWidth, picture->mHeight);
            quad.SetHotSpot(picture->mWidth / 2, picture->mHeight / 2);
            quad.SetColor(selected ? ARGB(255, 255, 255, 255) : ARGB(255, 120, 120, 120));
            float scale = height / picture->mHeight;
            r->RenderQuad(&quad, x, 118, 0, scale, scale);
        }
        MTGSetInfo * info = setlist.getInfo(mSets[i]);
        if (!info)
            continue;
        PanelLook::write(info->getName(), x, 200, 0.9f, selected ? PanelLook::gold() : PanelLook::grey(), JGETEXT_CENTER, 132);
        char buffer[64];
        sprintf(buffer, _("%i cards").c_str(), info->totalCards());
        PanelLook::write(buffer, x, 217, 0.8f, PanelLook::grey(), JGETEXT_CENTER);
    }
    PanelLook::write(mTaken ? ButtonHints::text("Cards and packs available.   {ok}   Continue") : ButtonHints::text("{left} / {right}   Browse      {ok}   Take this set"),
        PanelLook::kCenter, PanelLook::kHintY - 8, 0.85f, PanelLook::white(210), JGETEXT_CENTER, 440);
}
