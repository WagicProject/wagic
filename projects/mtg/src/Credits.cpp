#include "PrecompiledHeader.h"
#include "Learning.h"

#include "Challenges.h"
#include "Credits.h"
#include "PanelLook.h"
#include "GameApp.h"
#include "WonDeck.h"
#include "PlayerData.h"
#include "DeckStats.h"
#include "Translate.h"
#include "MTGDeck.h"
#include "GameObserver.h"
#include "GameStateShop.h"
#include "AIPlayer.h"
#include "AIPlayerUrza.h"
#include "TrophyPage.h"
#include "ThisDescriptor.h"


namespace
{
    bool isWon(int option)
    {
        GameOptionAward * award = dynamic_cast<GameOptionAward*> (&options[option]);
        return award && award->won();
    }

    //A deck with too few cards ends the duel before anything happens. Urza can also win on the very first turn
    bool wasPlayed(GameObserver * game)
    {
        if (game->turn)
            return true;
        for (size_t i = 0; i < game->players.size(); ++i)
            if (game->players[i]->game->battlefield->nb_cards || game->players[i]->game->graveyard->nb_cards)
                return true;
        return false;
    }

    bool isOpen(const string& option)
    {
        return options[option].number != 0;
    }
}

map <string, Unlockable *> Unlockable::unlockables;

Unlockable::Unlockable() 
{
}

void  Unlockable::setValue(string k , string v) 
{
    mValues[k] = v;
}

string Unlockable::getValue(string k) 
{
    return mValues[k];
}

bool Unlockable::isUnlocked() {
    string id = getValue("id");
    assert(id.size() > 0);
    //one that was switched on by hand can still be won
    GameOptionAward * award = dynamic_cast<GameOptionAward*> (&options[id]);
    return award ? award->won() : options[id].number != 0;
}

bool Unlockable::tryToUnlock(GameObserver * game) {
    if (isUnlocked())
        return false;

    string conditions = getValue("unlock_condition");
    
    Player * p = game->players[0];
    if (p->isAI())
        return false;

    // We need a card belonging to the player in order to call parceCastRestrictions
    // The goal is usually to create objects such as targetChoosers, that are usually required
    // for protection, or determining the card's owner
    //Therefore here any card is ok
    MTGCardInstance * dummyCard = p->game->battlefield->nb_cards 
        ? p->game->battlefield->cards[0]
        :  p->game->hand->nb_cards 
            ?  p->game->hand->cards[0]
            : p->game->library->nb_cards
                ?  p->game->library->cards[0]
                : NULL;

    AbilityFactory af(game);
    int meetConditions = conditions.size() 
        ? dummyCard 
            ? af.parseCastRestrictions(dummyCard, p, conditions) 
            : 0
        : 1;

    if (!meetConditions)
        return false;

    //the restrictions of cards know nothing of "this(...)": what they do not know they take as met
    const vector<string> parts = split(conditions, ',');
    for (size_t i = 0; i < parts.size(); ++i)
    {
        const size_t start = parts[i].find("this("), end = parts[i].rfind(')');
        if (start == string::npos || end == string::npos)
            continue;
        ThisDescriptorFactory factory;
        ThisDescriptor * rule = factory.createThisDescriptor(game, parts[i].substr(start + 5, end - start - 5));
        const bool met = rule && dummyCard && rule->match(dummyCard) > 0;
        SAFE_DELETE(rule);
        if (!met)
            return false;
    }

    // Unlock the award and return
    string id = getValue("id");
    assert(id.size() > 0);

    GameOptionAward* goa = (GameOptionAward*) &options[id]; 
    goa->giveAward();
    return true;
}

void Unlockable::load()
{
    std::string contents;
    if (! JFileSystem::GetInstance()->readIntoString("rules/awards.dat", contents))
        return;

    std::stringstream stream(contents);
    std::string s;

    Unlockable * current = NULL;
    while (std::getline(stream, s))
    {
        if (!s.size()) continue;
        if (s[s.size() - 1] == '\r') s.erase(s.size() - 1); //Handle DOS files
        if (!s.size()) continue;
        if (s[0] == '#') continue;

        if (s == "[award]")
        {
            current = NEW Unlockable();
            continue;
        }


        if (!current)
            continue;

        if (s == "[/award]")
        {
            string id = current->getValue("id");
            
            if (id.size())
                unlockables[id] = current;
            else 
                SAFE_DELETE(current);

            continue;
        }

        vector<string> keyValue = split(s,'=');
        if (keyValue.size() != 2)
            continue;

        current->setValue(keyValue[0], keyValue[1]);
    }
}

void Unlockable::Destroy()
{
    for (map<string, Unlockable *>::iterator it = unlockables.begin(); it != unlockables.end(); ++it) {
        SAFE_DELETE(it->second);
    }
    unlockables.clear();
}

CreditBonus::CreditBonus(int _value, string _text, bool challenge)
    : completedChallenge(challenge)
{
    value = _value;
    text = _text;
}

void CreditBonus::Render(float x, float y, WFont * font, float part)
{
    char buffer[512];
    const int earned = (int)(value * part + 0.5f);
    if (completedChallenge)
    {
        snprintf(buffer, sizeof(buffer), "+$%i", earned);
        PanelLook::write(PanelLook::with(_("Challenge completed  |  %s"), text), x, y, 1.f,
                         PanelLook::gold(), JGETEXT_LEFT, 354);
        PanelLook::write(buffer, SCREEN_WIDTH_F-12, y, 1.f, PanelLook::gold(), JGETEXT_RIGHT);
        return;
    }
    snprintf(buffer, sizeof(buffer), "%s: %i", text.c_str(), earned);
    font->DrawString(buffer, x, y);
}

static std::string kBgFile = "";

Credits::Credits()
{
    unlocked = -1;
    value = 0;
    gameLength = 0;
    showMsg = 0;
#ifdef PSP
    mSymbol = -1;
    mFirstLine = 0;
    mRevealAge = 0;
    mCheckedRewards = mChoiceDue = mSetTip = false;
#endif
    p1 = NULL;
    p2 = NULL;
    observer = NULL;
    mTournament=false;
    mMatch=false;
    mPlayerWin=false;
     mGamesWon=0;
     mGamesPlayed=0;
     mMatchesWon=0;
     mMatchesPlayed=0;
    mCountTime = 0;
    mCoinsHeard = 0;
    mCounted = false;
}

//The winnings are counted out: one line after the other, each number running up while its coins fall. The more a line
//is worth, the more coins it takes; a large sum ends in a rain of coins.
namespace
{
    const float kCoinEvery = 0.12f; //three sounds at most are mixed on the PSP: the coins are short, and this far apart
    const float kBetweenLines = 0.2f;
    const float kCountDelay = 0.5f;
    const int kRainFrom = 1000;
    const char * const kCoinSounds[] = { "coin.wav", "coin_2.wav", "coin_3.wav", "coin_4.wav", "coin_5.wav" };

    int coinsFor(int value)
    {
        return std::max(2, std::min(10, 2 + value / 110));
    }
}

int Credits::countedLines() const
{
    return bonus.size() ? (int) bonus.size() : 1;
}

//How much of a line has been counted, from 0 (not begun: the line is not shown yet) to 1
float Credits::countedPart(int line, float * start, int * coins) const
{
    float begin = kCountDelay;
    int nb = 0;
    for (int i = 0; i <= line; ++i)
    {
        if (i) begin += nb * kCoinEvery + kBetweenLines;
        nb = coinsFor(bonus.size() ? bonus[i]->value : value);
    }
    if (start) *start = begin;
    if (coins) *coins = nb;
    if (mCounted) return 1;
    if (mCountTime < begin) return 0;
    return std::min(1.0f, (mCountTime - begin + kCoinEvery * 0.5f) / (nb * kCoinEvery));
}

bool Credits::counting() const
{
    return !mCounted && value > 0 && p1 && observer && wasPlayed(observer) && !p1->isAI();
}

void Credits::finishCounting()
{
    mCounted = true;
}

void Credits::Update(float dt)
{
#ifdef PSP
    if (!mCheckedRewards)
    {
        mCheckedRewards = true;
        mChoiceDue = UnlockProgress::setChoiceDue();
        if (progress.unlockedSet >= 0) revealSet(progress.unlockedSet);
    }
    if (!counting())
    {
        if (mRevealAge == 0 && progress.unlockedSet >= 0)
            mSetTip = Learning::first(Learning::SET);
        if (mRevealAge == 0 && progress.unlockedDeck && options[Options::SFXVOLUME].number > 0)
            WResourceManager::Instance()->PlaySample("bonus.wav");
        mRevealAge += std::min(dt, 0.05f);
    }
#endif
    if (!counting()) return;
    const float before = mCountTime;
    mCountTime += std::min(dt, 0.05f);
    const bool sound = options[Options::SFXVOLUME].number > 0;
    float start = 0;
    int coins = 0;
    for (int line = 0; line < countedLines(); ++line)
    {
        countedPart(line, &start, &coins);
        for (int i = 0; i < coins; ++i)
        {
            const float at = start + i * kCoinEvery;
            if (at >= before && at < mCountTime)
            {
                //each coin of a line a little higher than the one before
                if (sound) WResourceManager::Instance()->PlaySample(kCoinSounds[mCoinsHeard % 5]);
                ++mCoinsHeard;
            }
        }
    }
    if (mCountTime >= start + coins * kCoinEvery + 0.25f)
    {
        mCounted = true;
        if (sound && value >= kRainFrom) WResourceManager::Instance()->PlaySample("coins.wav");
    }
}

Credits::~Credits()
{
    for (unsigned int i = 0; i < bonus.size(); ++i)
        if (bonus[i])
            delete bonus[i];
    bonus.clear();
    kBgFile = ""; //Reset the chosen background.
}

void Credits::compute(GameObserver* g, GameApp * _app, ChallengeList * challenges)
{
    if (!wasPlayed(g))
        return;
    p1 = g->players[0];
    p2 = g->players[1];
    observer = g;
    app = _app;
    showMsg = (WRand() % 3);

    //no credits when the AI plays :)
    if (p1->isAI())
        return;

    progress = UnlockProgress::duelEnded(g->didWin(p1) != 0, p2, _app->gameType);

    PlayerData * playerdata = NEW PlayerData(MTGCollection());
    if (progress.unlockedDeck)
        progress.copiedCards = giveCopyOf(p2->deckFile, playerdata);
    vector<Challenge> finished;
    if (challenges && p2->isAI())
    {
        const int shown = challenges->shown(g);
        if (shown >= 0)
            challengeNote = challenges->all[shown].counts() ? challenges->all[shown].progress(g) : _("Challenge: ") + challenges->all[shown].result(g, g->didWin(p1) != 0);
        finished = challenges->finish(g, g->didWin(p1) != 0);
        if (finished.size())
        {
            challengeNote = "";
            challenges->fill(CardFacts(playerdata->collection));
        }
        challenges->save();
    }
    if (p2->isAI() && g->didWin(p1))
    {
        gameLength = time(0) - g->startedAt;
        value = 500;
        if (app->gameType == GAME_TYPE_MOMIR)
            value = 800;//800 credits for momir
        int difficulty = options[Options::DIFFICULTY].number;
        if (options[Options::DIFFICULTY_MODE_UNLOCKED].number && difficulty)
        {
            CreditBonus * b = NEW CreditBonus(100 * difficulty, _("Difficulty Bonus"));
            bonus.push_back(b);
        }

        if (p1->life == 1)
        {
            CreditBonus * b = NEW CreditBonus(111, _("Last life point"));
            bonus.push_back(b);
        }

        int diff = p1->life - p2->life;
        if (diff < 0)
            diff = 0;
        if (diff > 10000)
            diff = 10000;
        if (diff)
        {
            CreditBonus * b = NEW CreditBonus(diff, _("Life bonus"));
            bonus.push_back(b);
        }

        if (p1->game->hand->nb_cards == 0)
        {
            CreditBonus * b = NEW CreditBonus(100, _("Limited Resources"));
            bonus.push_back(b);
        }
        
        if (p1->game->hand->nb_cards > 7)
        {
            CreditBonus * b = NEW CreditBonus(150, _("Arcane Encyclopedia"));
            bonus.push_back(b);
        }

        if (p1->game->hand->nb_cards == 7)
        {
            CreditBonus * b = NEW CreditBonus(77, _("Library of Alexandria"));
            bonus.push_back(b);
        }

        if (p1->game->library->nb_cards == 0)
        {
            CreditBonus * b = NEW CreditBonus(391, _("Decree of Theophilus"));
            bonus.push_back(b);
        }

        if ((p2->game->library->nb_cards == 0) && p1->game->library->nb_cards)
        {
            CreditBonus * b = NEW CreditBonus(p1->game->library->nb_cards * 3, _("Miller Bonus"));
            bonus.push_back(b);
        }

        if (g->turn < 15)
        {
            CreditBonus * b = NEW CreditBonus((20 - g->turn) * 17, _("Fast and Furious"));
            bonus.push_back(b);
        }

        GameOptionAward * goa = NULL;
        for (size_t i = 0; i < finished.size(); ++i)
            bonus.insert(bonus.begin() + i, NEW CreditBonus(finished[i].reward(), finished[i].text(), true));

        //New sets and opponents are not a matter of luck any more: see UnlockProgress
        if (unlocked == -1 && progress.unlockedDeck)
        {
            unlocked = 1;
            unlockedTextureName = "ai_unlocked.png";
            unlockedString = progress.unlockedDeckName;
            if (progress.unlockedSetName.size())
                unlockedString += _("  and the set  ") + progress.unlockedSetName;
#ifndef PSP
            if (options[Options::SFXVOLUME].number > 0)
                WResourceManager::Instance()->PlaySample("bonus.wav");
#endif
        }
        const string trophy = giveTrophies();
        if (unlocked == -1 && trophy.size() && trophy == TrophyPage::nameOf("aw_urza"))
        {
            //nothing else is worth telling now
            unlocked = 1;
            unlockedString = mTrophy = trophy;
            if (options[Options::SFXVOLUME].number > 0)
                WResourceManager::Instance()->PlaySample("bonus.wav");
        }
        if (unlocked == -1)
        {
            DeckStats * stats = DeckStats::GetInstance();
            stats->load(p1->GetCurrentDeckStatsFile());
            unlocked = isDifficultyUnlocked(stats);
            if (unlocked)
            {
                announce("prx_handler", "unlocked.png");
                goa = (GameOptionAward*) &options[Options::DIFFICULTY_MODE_UNLOCKED];
                goa->giveAward();
            }
            else
            {
                for (map<string, Unlockable *>::iterator it = Unlockable::unlockables.begin(); it !=  Unlockable::unlockables.end(); ++it) {
                    Unlockable * award = it->second;
                    const bool wasOpen = isOpen(award->getValue("id"));
                    if (award->tryToUnlock(g))
                    {
                        noteTrophy(award->getValue("id"), wasOpen);
                        unlocked = 1;
                        unlockedString = wasOpen ? TrophyPage::nameOf(award->getValue("id")) : award->getValue("unlock_text");
                        unlockedTextureName = wasOpen ? "" : award->getValue("unlock_img");
                        break;
                    }
                }
            }
            
            if (!unlocked)
            {
                if ((unlocked = isEvilTwinUnlocked()))
                {
                    announce("prx_eviltwin", "eviltwin_unlocked.png");
                    goa = (GameOptionAward*) &options[Options::EVILTWIN_MODE_UNLOCKED];
                    goa->giveAward();
                }
                else if ((unlocked = isCommanderUnlocked()))
                {
                    announce("prx_commander", "commander_unlocked.png");
                    goa = (GameOptionAward*) &options[Options::COMMANDER_MODE_UNLOCKED];
                    goa->giveAward();
                }
                else if ((unlocked = isRandomDeckUnlocked()))
                {
                    announce("prx_rnddeck", "randomdeck_unlocked.png");
                    goa = (GameOptionAward*) &options[Options::RANDOMDECK_MODE_UNLOCKED];
                    goa->giveAward();
                }
            }

            if (!unlocked && trophy.size())
            {
                unlocked = 1;
                unlockedTextureName = "";
                unlockedString = mTrophy = trophy;
            }

            if (unlocked && options[Options::SFXVOLUME].number > 0)
            {
                WResourceManager::Instance()->PlaySample("bonus.wav");
            }

        }

        vector<CreditBonus *>::iterator it;
        if (bonus.size())
        {
            CreditBonus * b = NEW CreditBonus(value, _("Victory"));
            bonus.insert(bonus.begin(), b);
            for (it = bonus.begin() + 1; it < bonus.end(); ++it)
                value += (*it)->value;
        }

        playerdata->credits += value;
        GameApp::mycredits = playerdata->credits;
        PriceList::updateKey();

    }
    else
    {
        unlocked = 0;
        for (size_t i = 0; i < finished.size(); ++i)
        {
            playerdata->credits += finished[i].reward();
            challengeNote = _("Challenge won: ") + finished[i].text();
        }
        GameApp::mycredits = playerdata->credits;
    }

    playerdata->save();
    SAFE_DELETE(playerdata);
}

/////// Tournament Mod ///////////
void Credits::computeTournament(GameObserver* g, GameApp * _app,bool tournament,bool match,bool playerWin,int gamesWon,int gamesPlayed,int matchesWon,int matchesPlayed)
{
    mTournament=tournament;
    mMatch=match;
    mPlayerWin=playerWin;
     mGamesWon=gamesWon;
     mGamesPlayed=gamesPlayed;
     mMatchesWon=matchesWon;
     mMatchesPlayed=matchesPlayed;

    if (!wasPlayed(g))
        return;
    p1 = g->players[0];
    p2 = g->players[1];
    observer = g;
    app = _app;
    showMsg = (WRand() % 3);

    //no credits when the AI plays :)
    if (p1->isAI())
        return;

    progress = UnlockProgress::duelEnded(mPlayerWin, p2, _app->gameType);

    PlayerData * playerdata = NEW PlayerData(MTGCollection());
    if (progress.unlockedDeck)
        progress.copiedCards = giveCopyOf(p2->deckFile, playerdata);
    if (p2->isAI() && mPlayerWin)
    {
        value = 500;
        if (app->gameType == GAME_TYPE_MOMIR)
            value = 800;
        int difficulty = options[Options::DIFFICULTY].number;
        if (options[Options::DIFFICULTY_MODE_UNLOCKED].number && difficulty)
        {
            CreditBonus * b = NEW CreditBonus(100 * mGamesWon * difficulty, _("Difficulty Bonus"));
            bonus.push_back(b);
        }
        if (mGamesWon==0)
        {
            CreditBonus * b = NEW CreditBonus(100, _("Game Bonus"));
            bonus.push_back(b);
        }
        if (mGamesWon>1)
        {
            CreditBonus * b = NEW CreditBonus(mGamesWon * 200, _("Won Game Bonus"));
            bonus.push_back(b);
        }
        if (mMatchesWon>1)
        {
            CreditBonus * b = NEW CreditBonus(mMatchesWon * 200, _("Won Matches Bonus"));
            bonus.push_back(b);
        }
        if ((mGamesWon==mGamesPlayed && mGamesPlayed>0) || (matchesWon==mMatchesPlayed && mMatchesPlayed>0))
        {
            CreditBonus * b = NEW CreditBonus(500, _("Perfect Bonus"));
            bonus.push_back(b);
        }
        if (mGamesWon>mGamesPlayed*0.80 && mGamesWon<mGamesPlayed)
        {
            CreditBonus * b = NEW CreditBonus(250, _("Won more than 80 percentage of games"));
            bonus.push_back(b);
        }


        GameOptionAward * goa = NULL;

        //New sets and opponents are not a matter of luck any more: see UnlockProgress
        if (unlocked == -1 && progress.unlockedDeck)
        {
            unlocked = 1;
            unlockedTextureName = "ai_unlocked.png";
            unlockedString = progress.unlockedDeckName;
            if (progress.unlockedSetName.size())
                unlockedString += _("  and the set  ") + progress.unlockedSetName;
#ifndef PSP
            if (options[Options::SFXVOLUME].number > 0)
                WResourceManager::Instance()->PlaySample("bonus.wav");
#endif
        }
        const string trophy = giveTrophies();
        if (unlocked == -1 && trophy.size() && trophy == TrophyPage::nameOf("aw_urza"))
        {
            //nothing else is worth telling now
            unlocked = 1;
            unlockedString = mTrophy = trophy;
            if (options[Options::SFXVOLUME].number > 0)
                WResourceManager::Instance()->PlaySample("bonus.wav");
        }
        if (unlocked == -1)
        {
            DeckStats * stats = DeckStats::GetInstance();
            stats->load(p1->GetCurrentDeckStatsFile());
            unlocked = isDifficultyUnlocked(stats);
            if (unlocked)
            {
                announce("prx_handler", "unlocked.png");
                goa = (GameOptionAward*) &options[Options::DIFFICULTY_MODE_UNLOCKED];
                goa->giveAward();
            }
            else
            {
                for (map<string, Unlockable *>::iterator it = Unlockable::unlockables.begin(); it !=  Unlockable::unlockables.end(); ++it) {
                    Unlockable * award = it->second;
                    const bool wasOpen = isOpen(award->getValue("id"));
                    if (award->tryToUnlock(g))
                    {
                        noteTrophy(award->getValue("id"), wasOpen);
                        unlocked = 1;
                        unlockedString = wasOpen ? TrophyPage::nameOf(award->getValue("id")) : award->getValue("unlock_text");
                        unlockedTextureName = wasOpen ? "" : award->getValue("unlock_img");
                        break;
                    }
                }
            }


            if (!unlocked && trophy.size())
            {
                unlocked = 1;
                unlockedTextureName = "";
                unlockedString = mTrophy = trophy;
            }

            if (unlocked && options[Options::SFXVOLUME].number > 0)
            {
                WResourceManager::Instance()->PlaySample("bonus.wav");
            }

        }

        vector<CreditBonus *>::iterator it;
        if (bonus.size())
        {
            CreditBonus * b = NEW CreditBonus(value, _("Victory"));
            bonus.insert(bonus.begin(), b);
            for (it = bonus.begin() + 1; it < bonus.end(); ++it)
                value += (*it)->value;
        }

        playerdata->credits += value;
        GameApp::mycredits = playerdata->credits;
        PriceList::updateKey();

    }
    else
    {
        unlocked = 0;
    }

    playerdata->save();
    SAFE_DELETE(playerdata);
}
/////// END Tournament Mod ///////////

JQuadPtr Credits::GetUnlockedQuad(string textureName)
{
    if (!textureName.size()) return JQuadPtr();

    JTexture * unlockedTex = WResourceManager::Instance()->RetrieveTexture(textureName);
    if (!unlockedTex) return JQuadPtr();

    return WResourceManager::Instance()->RetrieveQuad(
        unlockedTextureName,
        2.0f,
        2.0f, 
        static_cast<float>(unlockedTex->mWidth - 4),
        static_cast<float>(unlockedTex->mHeight - 4));
    
}

#ifdef PSP
namespace
{
    using namespace PanelLook;
    const int kRows = 5;

    void heading(const string& text, float y, float scale, PIXEL_TYPE ink)
    {
        WFont * font = WResourceManager::Instance()->GetWFont(Fonts::MENU_FONT);
        font->SetScale(scale);
        float width = font->GetStringWidth(text.c_str());
        if (width > 365) font->SetScale(scale * 365 / width);
        font->SetColor(SCREEN_COLOR(210,0,0,0));
        font->DrawString(text.c_str(), 241, y+2, JGETEXT_CENTER);
        font->SetColor(ink);
        font->DrawString(text.c_str(), 240, y, JGETEXT_CENTER);
        font->SetScale(1);
        font->SetColor(white());
    }

    void divider(float y)
    {
        JRenderer * r = JRenderer::GetInstance();
        r->FillRect(78,y,153,1,gold(90));
        r->FillRect(249,y,153,1,gold(90));
        r->FillPolygon(240,y,7,4,0,gold(200));
    }

    void progressLine(float x, const string& caption, int have, int need)
    {
        write(caption,x,186,0.95f,white(225),JGETEXT_CENTER,165);
        const float step = 115.0f/need;
        for (int i=0; i<need; ++i)
            JRenderer::GetInstance()->FillRect(x-56+i*step,208,step-4,3,gold(i<have ? 235 : 50));
    }
}

void Credits::scrollRewards(int direction)
{
    mFirstLine = std::max(0,std::min(countedLines()-kRows,mFirstLine+direction));
}

// The set id is known at unlock time. Look up its binder stamp once, never per frame.
void Credits::revealSet(int id)
{
    mSymbol = -1;
    mRevealAge = 0;
    MTGSetInfo * info = setlist.getInfo(id);
    if (!info) return;
    progress.unlockedSet = id;
    progress.unlockedSetName = info->getName();
    string codes;
    if (!JFileSystem::GetInstance()->readIntoString(WResourceManager::Instance()->graphicsFile("binder_symbols.txt"), codes)) return;
    istringstream lines(codes);
    string code;
    for (int n=0; getline(lines,code); ++n)
    {
        if (!code.empty() && code[code.size()-1]=='\r') code.resize(code.size()-1);
        if (code==info->id) { mSymbol=n; break; }
    }
}

void Credits::setChosen(int id)
{
    mChoiceDue = UnlockProgress::setChoiceDue();
    progress.points = UnlockProgress::points();
    if (id < 0) return;
    revealSet(id);
    mSetTip = Learning::first(Learning::SET);
    // A challenger may also have granted an expansion on the same duel.
    mRevealAge = 0.01f;
    if (options[Options::SFXVOLUME].number > 0)
        WResourceManager::Instance()->PlaySample("bonus.wav");
}

void Credits::renderAward()
{
    using namespace PanelLook;
    JRenderer * r = JRenderer::GetInstance();
    if (progress.unlockedSet >= 0)
    {
        const float age = options[Options::DISABLEIMPACT].number ? 2.f : mRevealAge;
        const float pulse = age < 1.2f ? sinf(age * 2.618f) : 0;
        const float x = 240, y = 162;
        JQuadPtr lights = WResourceManager::Instance()->RetrieveTempQuad("particles.png");
        if (lights.get())
        {
            JQuad glow(lights->mTex,0,0,32,32);
            glow.SetHotSpot(16,16);
            glow.SetColor(SCREEN_COLOR(75+(int)(64*pulse),255,167,39));
            r->RenderQuad(&glow,x,y,0,3.4f+pulse,1.9f+pulse);
        }
        JQuadPtr symbols = mSymbol < 0 ? JQuadPtr() : WResourceManager::Instance()->RetrieveTempQuad("binder_symbols.png");
        if (symbols.get())
        {
            JQuad stamp(symbols->mTex,(mSymbol%28)*18,(mSymbol/28)*18,18,18);
            stamp.SetHotSpot(9,9);
            const float size = 1.76f + 0.14f*pulse;
            stamp.SetColor(SCREEN_COLOR(235,27,14,0));
            r->RenderQuad(&stamp,x,y+1.5f,0,size,size);
            // Reinforce the thin, translucent strokes of the 18px binder stamp.
            stamp.SetColor(gold());
            r->RenderQuad(&stamp,x,y,0,size,size);
            stamp.SetColor(SCREEN_COLOR(230,255,235,171));
            r->RenderQuad(&stamp,x,y,0,size,size);
        }
        else
            write(setlist[progress.unlockedSet],x,y-6,1,gold(),JGETEXT_CENTER);
        const bool compact = progress.unlockedDeck || progress.challenger;
        write(mSetTip && compact ? _("New set unlocked. Look for its cards and packs in the Shop.") :
            _("New set unlocked"),240,179,0.98f,gold(),JGETEXT_CENTER,425);
        heading(progress.unlockedSetName,195,1.08f,white());
        if (mSetTip && !compact)
            write(_("Look for its cards and packs in the Shop."),240,217,.94f,white(),JGETEXT_CENTER,390);
        if (progress.unlockedDeck)
            write(with(progress.copiedCards ? _("%s joins your opponents, and their deck is yours too") : _("New opponent    %s"),progress.unlockedDeckName),
                240,217,.9f,gold(),JGETEXT_CENTER,425);
        return;
    }
    if (progress.unlockedDeck)
    {
        write(_("New opponent unlocked"),240,177,1,gold(),JGETEXT_CENTER);
        heading(progress.unlockedDeckName,195,1.14f,white());
        if (progress.copiedCards)
        {
            char line[120];
            snprintf(line,sizeof(line),_("A copy of their deck is yours: %i cards").c_str(),progress.copiedCards);
            write(line,240,217,.94f,gold(),JGETEXT_CENTER,390);
        }
    }
    else if (progress.challenger)
    {
        //a trophy of the same duel must not hide them
        const bool two = mTrophy.size() > 0;
        heading(_("A challenger approaches"),two ? 163 : 166,1, gold());
        write(_("Win to unlock this opponent and get their deck"),240,two ? 183 : 191,1,white(),JGETEXT_CENTER);
        if (two)
            write(string(_("Trophy won")) + "    " + mTrophy,240,198,.9f,gold(),JGETEXT_CENTER,425);
    }
    else if (unlocked > 0)
    {
        JQuadPtr q = GetUnlockedQuad(unlockedTextureName);
        if (q.get())
        {
            JQuad banner(q->mTex,2,2,q->mWidth,q->mHeight);
            r->RenderQuad(&banner,125,155,0,230.f/q->mWidth,55.f/q->mHeight);
            write(unlockedString,240,210,1,gold(),JGETEXT_CENTER,390);
        }
        else
        {
            write(_("Trophy won"),240,177,1,gold(),JGETEXT_CENTER);
            heading(unlockedString,197,1.14f,white());
        }
    }
    else if (progress.counted)
    {
        progressLine(154,mChoiceDue ? _("New set ready") : _("Next set"),progress.points,UnlockProgress::kPointsPerSet);
        progressLine(326,progress.wins >= UnlockProgress::kWinsPerChallenger ? _("Challenger waiting") : _("Next challenger"),
            progress.wins,UnlockProgress::kWinsPerChallenger);
    }
}

void Credits::Render()
{
    using namespace PanelLook;
    renderBackground(80);
    const bool valid = observer && p1 && p2 && wasPlayed(observer);
    const bool solo = valid && !p1->isAI() && p2->isAI();
    const bool won = valid && (mMatch || mTournament ? mPlayerWin : observer->didWin(p1));
    char buf[120];
    if (!valid)
        write(_("Check that your deck has enough cards."),240,110,1.1f,white(),JGETEXT_CENTER);
    else if (!solo)
        heading(won ? _("Player 1 wins") : _("Player 2 wins"),90,1.5f,gold());
    else
    {
        heading(won ? _("Victory") : _("Defeat"),won ? 9 : 43,1.52f,won ? gold() : white());
        if (won)
        {
            int total = 0;
            const int count = countedLines();
            const bool rolling = counting();
            if (!rolling) total = value;
            for (int i=0; rolling && i<count; ++i)
            {
                float part = countedPart(i);
                int n = bonus.empty() ? value : bonus[i]->value;
                total += (int)(n*part+0.5f);
                if (part > 0) mFirstLine = std::max(0,i-kRows+1);
            }
            snprintf(buf,sizeof(buf),_("+%i credits").c_str(),total);
            write(buf,240,39,1.38f,white(),JGETEXT_CENTER,350);
            divider(65);
            const float step = count >= kRows ? 15.f : 18.f;
            const float top = 103 - (std::min(count,kRows)-1)*step/2;
            for (int i=mFirstLine; i<count && i<mFirstLine+kRows; ++i)
            {
                float part = rolling ? countedPart(i) : 1;
                const float y = top + (i-mFirstLine)*step;
                const bool task = i && bonus[i]->completedChallenge;
                if (task) JRenderer::GetInstance()->FillPolygon(94,y+6,6,4,0,gold());
                const string label = i ? bonus[i]->text : _("Duel reward");
                write(label,104,y,1,task ? gold() : white(part ? 245 : 115),JGETEXT_LEFT,211);
                int n = bonus.empty() ? value : bonus[i]->value;
                snprintf(buf,sizeof(buf),"%i",(int)(n*part+0.5f));
                write(buf,376,y,1,gold(part ? 255 : 120),JGETEXT_RIGHT,56);
            }
            if (count>kRows)
            {
                if (mFirstLine) SimpleMenu::RenderButtonHint(JGE_BTN_UP,"",396,74);
                if (mFirstLine+kRows<count) SimpleMenu::RenderButtonHint(JGE_BTN_DOWN,"",396,132);
            }
        }
        else if (progress.counted)
            write(_("You earned a point toward a new set."),240,96,1.06f,gold(),JGETEXT_CENTER,395);
        if (mMatch || mTournament)
        {
            snprintf(buf,sizeof(buf),_("Games won   %i / %i").c_str(),mGamesWon,mGamesPlayed);
            write(buf,18,14,.85f,white(),JGETEXT_LEFT,130);
            if (mTournament)
            {
                snprintf(buf,sizeof(buf),_("Matches won   %i / %i").c_str(),mMatchesWon,mMatchesPlayed);
                write(buf,462,14,.85f,white(),JGETEXT_RIGHT,130);
            }
        }
        if (challengeNote.size() && !counting() && progress.unlockedSet < 0) //the symbol of a new set stands there
            write(challengeNote,240,won ? 148 : 120,1.02f,white(),JGETEXT_CENTER,395);
        if (!counting()) renderAward();
    }
    divider(235);
}
#else
void Credits::Render()
{
    if (!p1)
        return;
    JRenderer * r = JRenderer::GetInstance();
#if !defined (PSP)
    //Now it's possibile to randomly use up to 10 background images for post-match credits (if random index is 0, it will be rendered the default "bgdeckeditor.jpg" image).
    JTexture * wpTex = NULL;
    if(kBgFile == ""){
        char temp[4096];
        sprintf(temp, "bgdeckeditor%i.jpg", std::rand() % 10);
        kBgFile.assign(temp);
        wpTex = WResourceManager::Instance()->RetrieveTexture(kBgFile);
        if (wpTex) {
            JQuadPtr wpQuad = WResourceManager::Instance()->RetrieveTempQuad(kBgFile);
            if (wpQuad.get())
                r->RenderQuad(wpQuad.get(), 0, 0, 0, SCREEN_WIDTH_F / wpQuad->mWidth, SCREEN_HEIGHT_F / wpQuad->mHeight);
            else {
               kBgFile = "bgdeckeditor.jpg"; //Fallback to default background image for post-match credits.
               wpTex = NULL;
            }
        } else
            kBgFile = "bgdeckeditor.jpg"; //Fallback to default background image for post-match credits.
    }
    if(!wpTex)
        wpTex = WResourceManager::Instance()->RetrieveTexture(kBgFile);
    if (wpTex)
    {
        JQuadPtr wpQuad = WResourceManager::Instance()->RetrieveTempQuad(kBgFile);
        r->RenderQuad(wpQuad.get(), 0, 0, 0, SCREEN_WIDTH_F / wpQuad->mWidth, SCREEN_HEIGHT_F / wpQuad->mHeight);
    }
#else
    JTexture * wpTex = WResourceManager::Instance()->RetrieveTexture("pspbgdeckeditor.jpg");
    if (wpTex)
    {
        JQuadPtr wpQuad = WResourceManager::Instance()->RetrieveTempQuad("pspbgdeckeditor.jpg");
        r->RenderQuad(wpQuad.get(), 0, 0, 0, SCREEN_WIDTH_F / wpQuad->mWidth, SCREEN_HEIGHT_F / wpQuad->mHeight);
    }
#endif
    WFont * f = WResourceManager::Instance()->GetWFont(Fonts::MAIN_FONT);
    WFont * f2 = WResourceManager::Instance()->GetWFont(Fonts::MENU_FONT);
    WFont * f3 = WResourceManager::Instance()->GetWFont(Fonts::MAGIC_FONT);
    f->SetScale(1);
    f->SetColor(ARGB(255,255,255,255));
    f2->SetScale(1);
    f2->SetColor(ARGB(255,255,255,255));
    f3->SetScale(1);
    f3->SetColor(ARGB(255,255,255,255));
    char buffer[512];

    if (!wasPlayed(observer))
    {
        sprintf(buffer, "%s", _("Please check your deck (not enough cards?)").c_str());
    }
    else
    {
        if (!p1->isAI() && p2->isAI())
        {
            if (observer->didWin(p1) || mPlayerWin)
            {
                int counted = 0; //the sum grows as the lines are counted
                if (!counting())
                    counted = value;
                else if (bonus.size())
                    for (size_t i = 0; i < bonus.size(); ++i)
                        counted += (int) (bonus[i]->value * countedPart((int) i) + 0.5f);
                else
                    counted = (int) (value * countedPart(0) + 0.5f);
                sprintf(buffer, _("Congratulations! You earn $%i").c_str(), counted);
                //a trophy of the same duel must not hide a challenger: it gets one line, without its picture
                JQuadPtr unlockedQuad = progress.challenger ? JQuadPtr() : GetUnlockedQuad(unlockedTextureName);
                if (unlockedQuad)
                {
                    showMsg = 0;
                    unlockedQuad->SetHotSpot(unlockedQuad->mWidth/2,0);
                    r->RenderQuad(unlockedQuad.get(), SCREEN_WIDTH_F/2, 20, 0, 400.f / unlockedQuad->mWidth, 100.f / unlockedQuad->mHeight);
                }
                if (progress.challenger && mTrophy.size())
                    PanelLook::write(string(_("Trophy won")) + "    " + mTrophy, PanelLook::kCenter, 84, 1, PanelLook::gold(), JGETEXT_CENTER);
                else if (unlockedString.size())
                {
                    f2->DrawString(unlockedString.c_str(), SCREEN_WIDTH / 2, 80, JGETEXT_CENTER);
                }
                if (progress.challenger)
                {
                    showMsg = 0;
                    PanelLook::write(_("A challenger approaches!"), PanelLook::kCenter, 34, 1.5f, PanelLook::gold(), JGETEXT_CENTER);
                    PanelLook::write(_("Beat them and they join your opponents, and you get their deck"), PanelLook::kCenter, 62, 0.85f, PanelLook::white(220),
                        JGETEXT_CENTER);
                }
            }
            else
            {
                sprintf(buffer, "%s", _("You have been defeated").c_str());
            }
        }
        else
        {
            int winner = 2;
            if (observer->didWin(p1))
            {
                winner = 1;
            }
            int p0life = p1->life;
            sprintf(buffer, _("Player %i wins (%i)").c_str(), winner, p0life);
        }
    }

    if (wasPlayed(observer) && !p1->isAI() && p2->isAI())
        UnlockProgress::renderProgress(progress, 310, 214);

    float y = 130;

    if (showMsg == 1)
        y = 50;
    vector<CreditBonus *>::iterator it;
    for (it = bonus.begin(); it < bonus.end(); ++it)
    {
        //a line is written when its turn to be counted comes; its place is kept, so that nothing moves
        float part = counting() ? countedPart((int) (it - bonus.begin())) : 1;
        if (part > 0) (*it)->Render(10, y, f3, part);
        y += 12;
    }
    f2->DrawString(buffer, 10, y);
    y += 15;

    //!!

    if (mMatch){
        if (mGamesPlayed>0){
            sprintf(buffer, _("Games Won: %i of %i (%i %%)").c_str(), mGamesWon,mGamesPlayed, (int)(mGamesWon*100/mGamesPlayed));
            f->DrawString(buffer, 10, y);
            y += 10;
        }
        if (value>0 && mGamesPlayed>0){
            sprintf(buffer, _("$ per game: %i").c_str(), (int) (value / mGamesPlayed));
            f->DrawString(buffer, 10, y);
            y += 10;
        }
        showMsg = 0;

    } else if (mTournament){
        if (mGamesPlayed>0){
            sprintf(buffer, _("Games Won: %i of %i (%i %%)").c_str(),mGamesWon, mGamesPlayed,(int)(mGamesWon*100/mGamesPlayed));
            f->DrawString(buffer, 10, y);
            y += 10;
        }
        if (mMatchesPlayed>0){
            sprintf(buffer, _("Matches Won: %i of %i (%i %%)").c_str(),mMatchesWon, mMatchesPlayed,(int)(mMatchesWon*100/mMatchesPlayed));
            f->DrawString(buffer, 10, y);
            y += 10;
        }
        if (value>0 && mGamesPlayed>0){
            sprintf(buffer, _("$ per game: %i").c_str(), (int) (value / mGamesPlayed));
            f->DrawString(buffer, 10, y);
            y += 10;
        }
        showMsg = 0;
    }
    else  if (observer->didWin(p1) && this->gameLength != 0)
    {
        sprintf(buffer, _("Game length: %i turns (%i seconds)").c_str(), observer->turn, this->gameLength);
        f->DrawString(buffer, 10, y);
        y += 10;
        sprintf(buffer, _("$ per minute: %i").c_str(), (int) (60 * value / this->gameLength));
        f->DrawString(buffer, 10, y);
        y += 10;
        showMsg = 0;
    }

    if (showMsg == 1)
    {
        f2->DrawString(_("There's more!").c_str(), 10, y + 15);
        f->DrawString(_("Mods, additional cards, updates and more at:").c_str(), 10, y + 30);
        f2->DrawString("Discord and GitHub: Wagic game", 10, y + 42);
    }

}

#endif

int Credits::isDifficultyUnlocked(DeckStats * stats)
{
    if (isWon(Options::DIFFICULTY_MODE_UNLOCKED))
        return 0;
    int nbAIDecks = AIPlayer::getTotalAIDecks();

    int wins = 0;

    for (int i = 0; i < nbAIDecks; ++i) 
    {
        char aiSmallDeckName[512];
        sprintf(aiSmallDeckName, "ai_baka_deck%i", i+1);
        int percentVictories = stats->percentVictories(string(aiSmallDeckName));
        if (percentVictories >= 67)
            wins++;
        if (wins >= 10)
            return 1;
    }
    return 0;
}

void Credits::noteTrophy(const string& option, bool wasOpen)
{
    mTrophy = TrophyPage::nameOf(option);
    const string prize = wasOpen ? "" : TrophyPage::prizeOf(option);
    if (prize.size())
        mTrophy += " (" + prize + ")";
}

//Before the award is given: what was open already is only a trophy now
void Credits::announce(const string& option, const string& picture)
{
    const bool wasOpen = isOpen(option);
    noteTrophy(option, wasOpen);
    unlockedTextureName = wasOpen ? "" : picture;
    unlockedString = wasOpen ? TrophyPage::nameOf(option) : "";
}

//The trophies that open nothing. Returns the name of the greatest one won now
string Credits::giveTrophies()
{
    string name;
    const int turnsOfOne = 5;
    if (((GameOptionAward&) options[Options::AWARD_FIRSTWIN]).giveAward())
        name = TrophyPage::nameOf("aw_firstwin");
    if (!mMatch && !mTournament && observer->turn <= 2 * turnsOfOne && ((GameOptionAward&) options[Options::AWARD_QUICK]).giveAward())
        name = TrophyPage::nameOf("aw_quick");
    AIPlayer * ai = dynamic_cast<AIPlayer*> (p2);
    if (ai && ai->deckId == AIPlayerUrza::kDeck && ((GameOptionAward&) options[Options::AWARD_URZA]).giveAward())
        name = TrophyPage::nameOf("aw_urza");
    return name;
}

int Credits::isEvilTwinUnlocked()
{
    if (isWon(Options::EVILTWIN_MODE_UNLOCKED))
        return 0;
    if (p1->game->inPlay->nb_cards && (p1->game->inPlay->nb_cards == p2->game->inPlay->nb_cards))
        return 1;
    return 0;
}

int Credits::isCommanderUnlocked()
{
    if (isWon(Options::COMMANDER_MODE_UNLOCKED))
        return 0;
    if (p1->life >= 40 && p2->game->graveyard->nb_cards && (p1->game->graveyard->nb_cards < p2->game->graveyard->nb_cards))
        return 1;
    return 0;
}

int Credits::isRandomDeckUnlocked()
{
    if (0 == options[Options::DIFFICULTY].number)
        return 0;
    if (isWon(Options::RANDOMDECK_MODE_UNLOCKED))
        return 0;
    if (p1->life >= 20)
        return 1;
    return 0;
}

int Credits::addCreditBonus(int value)
{
    PlayerData * playerdata = NEW PlayerData();
    playerdata->credits += value;
    GameApp::mycredits = playerdata->credits;
    playerdata->save();
    SAFE_DELETE(playerdata);
    return value;
}
/*
 * adds a Card to a deck
 * @param cardId id of the card
 * @param collection deck representing player's collection
 */
int Credits::addCardToCollection(int cardId, MTGDeck * collection)
{
    return collection->add(cardId);
}

/*
 * adds a Card to player's collection
 * prefer to call the above function if you want to add several cards, since saving is expensive
 */
int Credits::addCardToCollection(int cardId)
{
    PlayerData * playerdata = NEW PlayerData(MTGCollection());
    int result = addCardToCollection(cardId, playerdata->collection);
    playerdata->collection->save();
    return result;
}

int Credits::unlockSetByName(string name)
{
    int setId = setlist.findSet(name);
    if (setId < 0)
        return 0;

    GameOptionAward* goa = (GameOptionAward*) &options[Options::optionSet(setId)];
    goa->giveAward();
    options.save();
    return setId + 1; //We add 1 here to show success/failure. Be sure to subtract later.

}

int Credits::unlockRandomSet(bool force)
{
    int setId = WRand() % setlist.size();

    if (force)
    {
        int init = setId;
        bool found = false;
        do
        {
            if (1 != options[Options::optionSet(setId)].number)
                found = true;
            else
            {
                setId++;
                if (setId == setlist.size())
                    setId = 0;
            }
        } while (setId != init && !found);
    }

    if (1 == options[Options::optionSet(setId)].number)
        return 0;

    GameOptionAward* goa = (GameOptionAward*) &options[Options::optionSet(setId)];
    goa->giveAward();
    options.save();
    return setId + 1; //We add 1 here to show success/failure. Be sure to subtract later.
}


