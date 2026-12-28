#include "PrecompiledHeader.h"
#include "MenuSound.h"

#include "TrophyPage.h"
#include "Credits.h"
#include "GameOptions.h"
#include "GameStateBinders.h"
#include "MTGDeck.h"
#include "PanelLook.h"
#include "PlayerData.h"
#include "SimpleMenu.h"
#include "Translate.h"
#include <time.h>

namespace
{
    enum Counts { ONCE, WINS, OPPONENTS, VETERAN, SETS_OPEN, CARDS, VALUE, SETS_FULL, FOILS, EVERY_SET, NB_COUNTS };

    struct Trophy
    {
        const char * option; //the award it stands for, if it is won once
        const char * name;
        const char * how; //%s: the number to reach
        const char * prize; //what it opens
        int counts;
        int levels[3];
    };

    //In the order of the pictures on the sheets trophy_art_1.png and trophy_art_2.png, 12 on each
    const Trophy kTrophies[] = {
        { "aw_firstwin", "First win", "Win a duel.", "", ONCE, { 1, 0, 0 } },
        { "", "Champion", "Win %s duels against the computer.", "", WINS, { 10, 50, 200 } },
        { "", "Challenger", "Have %s opponents. Beat challengers to add more.", "", OPPONENTS, { 30, 60, 120 } },
        { "aw_quick", "Quick draw", "Win by your fifth turn.", "", ONCE, { 1, 0, 0 } },
        { "prx_morinfen", "Close call", "Win with 4 life or less.", "Morinfen mode", ONCE, { 1, 0, 0 } },
        { "prx_horde", "Full of life", "Win with 26 life or more.", "Horde mode", ONCE, { 1, 0, 0 } },
        { "prx_commander", "Untouchable", "Win with 40 life or more and the smaller graveyard.", "Commander", ONCE, { 1, 0, 0 } },
        { "prx_eviltwin", "Mirror match", "Win with as many cards in play as your opponent.", "Evil Twin", ONCE, { 1, 0, 0 } },
        { "prx_handler", "Veteran", "With one deck, beat 10 opponents two times out of three.", "difficulty levels", VETERAN, { 10, 0, 0 } },
        { "prx_rnddeck", "Long odds", "Win with 20 life or more on a harder difficulty.", "random decks", ONCE, { 1, 0, 0 } },
        { "prx_paradise", "Bird watcher", "Win with Birds of Paradise in play.", "Paradise mode", ONCE, { 1, 0, 0 } },
        { "prx_rimom", "Lucky eight", "Win with exactly 8 lands in play.", "Momir mode", ONCE, { 1, 0, 0 } },
        { "prx_timreh", "Light traveler", "Win with fewer than 10 lands in play.", "Hermit Druid mode", ONCE, { 1, 0, 0 } },
        { "prx_geirkztilb", "Land baron", "Win with 19 lands or more in play.", "Blitzkrieg mode", ONCE, { 1, 0, 0 } },
        { "prx_rewehenots", "Armory", "Win with 11 Equipment or more in play.", "Stone Hewer mode", ONCE, { 1, 0, 0 } },
        { "prx_karona", "Heart of fire", "Win with 8 red mana symbols on your cards in play.", "False God mode", ONCE, { 1, 0, 0 } },
        { "prx_titania", "Heart of the forest", "Win with 8 green mana symbols on your cards in play.", "Titania mode", ONCE, { 1, 0, 0 } },
        { "", "Explorer", "Unlock %s sets.", "", SETS_OPEN, { 25, 75, 200 } },
        { "", "Collector", "Own %s different cards.", "", CARDS, { 500, 2500, 10000 } },
        { "", "Treasure", "Own cards worth $%s.", "", VALUE, { 10000, 50000, 250000 } },
        { "", "Full binder", "Complete the binders of %s sets.", "", SETS_FULL, { 1, 10, 50 } },
        { "", "Shining", "Find %s foil cards.", "", FOILS, { 10, 50, 250 } },
        { "aw_allsets", "Every last card", "Complete the binder of every set.", "Urza and the Dream Pack", EVERY_SET, { 0, 0, 0 } },
        { "aw_urza", "Planeswalker", "Beat Urza, who waits once every set is complete.", "", ONCE, { 1, 0, 0 } }
    };
    const int kNbTrophies = sizeof(kTrophies) / sizeof(*kTrophies);

    //The sheets: a picture is 63 dots wide, a rim 96 by 108 with its centre at (48, 43.25), both drawn at two thirds
    const float kArt = 63, kRimWidth = 96, kRimHeight = 108, kCentreX = 48, kCentreY = 43.25f, kFoot = 91.25f;
    const float kScale = 2 / 3.0f, kSmall = kScale * 22.5f / 25.5f;
    const float kGrow = 0.12f;

    float plateX(int index)
    {
        return 46 + index % 6 * 77.5f; //six on a shelf
    }

    float arrowY(int index)
    {
        return index / 6 % 2 ? 200.0f : 106.0f;
    }

    string thousands(int value)
    {
        char text[16];
        snprintf(text, sizeof(text), "%i", value);
        string result = text;
        for (int at = (int) result.size() - 3; at > 0; at -= 3)
            result.insert(at, ",");
        return result;
    }

    GameOptionAward * awardOf(const Trophy& trophy)
    {
        return *trophy.option ? dynamic_cast<GameOptionAward*> (&options[trophy.option]) : NULL;
    }

    //All the results of the player, from the files of their decks. "tamed": how many opponents their best deck beats two times out of three
    void countWins(int& wins, int& tamed)
    {
        wins = tamed = 0;
        JFileSystem * fs = JFileSystem::GetInstance();
        const string folder = options.profileFile("stats", "", false) + "/";
        const vector<string> files = fs->scanfolder(folder);
        for (size_t i = 0; i < files.size(); ++i)
        {
            string contents;
            if (files[i].find("player_deck") == string::npos || !fs->readIntoString(folder + files[i], contents))
                continue;
            std::stringstream lines(contents);
            string line, games, victories;
            int beaten = 0;
            while (std::getline(lines, line))
            {
                if (line.compare(0, 3, "ai_") || !std::getline(lines, games) || !std::getline(lines, victories))
                    continue;
                const int played = atoi(games.c_str()), won = atoi(victories.c_str());
                wins += won;
                if (played > 0 && 100 * won / played >= 67)
                    ++beaten;
            }
            tamed = std::max(tamed, beaten);
        }
    }
}

TrophyPage::TrophyPage() :
    mSelected(-1), mRest(1), mFrom(0)
{
}

string TrophyPage::prizeOf(const string& option)
{
    for (int i = 0; i < kNbTrophies; ++i)
        if (option == kTrophies[i].option && *kTrophies[i].prize)
            return _(kTrophies[i].prize);
    return "";
}

string TrophyPage::nameOf(const string& option)
{
    for (int i = 0; i < kNbTrophies; ++i)
        if (option == kTrophies[i].option)
            return _(kTrophies[i].name);
    return "";
}

void TrophyPage::open(PlayerData * player, int setsComplete, int sets)
{
    count(player, setsComplete, sets);
    mRest = 1;
    mMotion.stop();
    if (mSelected >= 0)
        return;
    //the first time: on one just won, else on the one the player is closest to
    float best = -1;
    mSelected = 0;
    for (int i = 0; i < kNbTrophies; ++i)
    {
        const Plate& plate = mPlates[i];
        const float close = plate.fresh ? 2 : plate.next > 1 ? (float) plate.have / plate.next : 0;
        if (close > best)
        {
            best = close;
            mSelected = i;
        }
    }
}

void TrophyPage::count(PlayerData * player, int setsComplete, int sets)
{
    int have[NB_COUNTS] = { 0 };
    countWins(have[WINS], have[VETERAN]);
    have[OPPONENTS] = options[Options::AIDECKS_UNLOCKED].number;
    have[SETS_FULL] = have[EVERY_SET] = setsComplete;
    for (int i = 0; i < setlist.size(); ++i)
        if (options[Options::optionSet(i)].number)
            ++have[SETS_OPEN];
    if (MTGDeck * collection = player ? player->collection : NULL)
    {
        for (map<int, int>::iterator it = collection->cards.begin(); it != collection->cards.end(); ++it)
            if (it->second > 0 && GameStateBinders::holds(MTGCollection()->getCardById(it->first)))
                ++have[CARDS];
        for (std::set<int>::const_iterator it = collection->foilPrintings.begin(); it != collection->foilPrintings.end(); ++it)
            if (GameStateBinders::holds(MTGCollection()->getCardById(*it)))
                ++have[FOILS];
        have[VALUE] = collection->totalPrice();
    }

    mPlates.clear();
    for (int i = 0; i < kNbTrophies; ++i)
    {
        const Trophy& trophy = kTrophies[i];
        Plate plate;
        plate.metal = plate.next = 0;
        plate.have = have[trophy.counts];
        plate.open = plate.fresh = false;
        GameOptionAward * award = awardOf(trophy);
        if (award)
        {
            plate.next = trophy.counts == EVERY_SET ? sets : trophy.levels[0];
            if (award->won() || (i == 0 && have[WINS]))
            {
                plate.metal = 3;
                plate.next = 0;
                plate.fresh = award->won() && !award->isViewed();
                const time_t when = award->when();
                const tm * day = award->won() ? localtime(&when) : NULL;
                char text[32];
                if (day && strftime(text, sizeof(text), "%d %b %Y", day))
                    plate.date = *text == '0' ? text + 1 : text;
            }
            else
                plate.open = award->number != 0;
        }
        else
        {
            while (plate.metal < 3 && plate.have >= trophy.levels[plate.metal])
                ++plate.metal;
            plate.next = plate.metal < 3 ? trophy.levels[plate.metal] : 0;
        }
        mPlates.push_back(plate);
    }
}

void TrophyPage::leave()
{
    if (!options.newAward())
        return;
    for (int i = Options::BEGIN_AWARDS; i < Options::SET_UNLOCKS + setlist.size(); ++i)
    {
        GameOptionAward * award = dynamic_cast<GameOptionAward*> (&options[i]);
        if (award)
            award->setViewed(true);
    }
    for (map<string, Unlockable *>::iterator it = Unlockable::unlockables.begin(); it != Unlockable::unlockables.end(); ++it)
    {
        GameOptionAward * award = dynamic_cast<GameOptionAward*> (&options[it->second->getValue("id")]);
        if (award)
            award->setViewed(true);
    }
    options.save();
}

void TrophyPage::update(float dt, JButton key)
{
    mRest += dt;
    mMotion.update(dt);
    const int step = key == JGE_BTN_LEFT ? -1 : key == JGE_BTN_RIGHT ? 1 : key == JGE_BTN_UP ? -kPerRow : key == JGE_BTN_DOWN ? (int) kPerRow : 0;
    if (!step)
        return;
    mFrom = mSelected;
    mSelected = (mSelected + step + kNbTrophies) % kNbTrophies;
    mMotion.stop();
    if (key == JGE_BTN_UP || key == JGE_BTN_DOWN)
        mMotion.start(key == JGE_BTN_DOWN ? 1 : -1);
    MenuSound::play(MenuSound::MOVE);
    mRest = 0;
}

string TrophyPage::footer() const
{
    int won = 0;
    for (size_t i = 0; i < mPlates.size(); ++i)
        if (mPlates[i].metal) ++won;
    char text[64];
    snprintf(text, sizeof(text), _("%i of %i trophies").c_str(), won, kNbTrophies);
    string result = text;
    snprintf(text, sizeof(text), "   %i / %i", mSelected / kPerPage + 1, (kNbTrophies + kPerPage - 1) / kPerPage);
    return result + text;
}

void TrophyPage::renderPlate(int index, JQuad * art, JQuad * metal, float t, float offset)
{
    JRenderer * r = JRenderer::GetInstance();
    const int place = index % kPerPage;
    const Plate& plate = mPlates[index];
    const float grown = index == mSelected ? t : 0, scale = kSmall + (kScale - kSmall) * grown;
    const float x = plateX(index), y = (place < kPerRow ? 103 : 196) + offset - (kFoot - kCentreY) * scale - 2 * grown;
    if (y + kFoot * scale < ShelfMotion::top() || y - kCentreY * scale > ShelfMotion::top() + ShelfMotion::height())
        return;
    if (grown > 0)
    {
        JQuad glow(metal->mTex, 384, 0, 64, 64);
        glow.SetHotSpot(32, 32);
        glow.SetColor(SCREEN_COLOR((int) (230 * grown), 255, 255, 255));
        r->RenderQuad(&glow, x, y + 3, 0, 1.72f, 1.72f);
    }
    if (art)
    {
        const int cell = place + (plate.metal ? 0 : (int) kPerPage);
        JQuad picture(art->mTex, cell % 8 * kArt, cell / 8 * kArt, kArt, kArt);
        picture.SetHotSpot(kArt / 2, kArt / 2);
        r->RenderQuad(&picture, x, y, 0, scale, scale);
    }
    else
    {
        //no sheets of pictures: a star in the metal of the plate, on dark felt
        static const PIXEL_TYPE metals[] = { SCREEN_COLOR(255, 74, 70, 66), SCREEN_COLOR(255, 206, 128, 84), SCREEN_COLOR(255, 196, 206, 220), SCREEN_COLOR(255, 240, 200, 92) };
        r->FillCircle(x, y, 31 * scale, plate.metal ? SCREEN_COLOR(255, 24, 44, 38) : SCREEN_COLOR(255, 22, 20, 18));
        SimpleMenu::RenderStar(x, y, 20 * scale, 24 * scale, 5 * scale, metals[plate.metal]);
    }
    JQuad rim(metal->mTex, plate.metal * kRimWidth, 0, kRimWidth, kRimHeight);
    rim.SetHotSpot(kCentreX, kCentreY);
    r->RenderQuad(&rim, x, y, 0, scale, scale);
    if (plate.fresh)
        SimpleMenu::RenderStar(x + 17, y - 17, 6, 8, 1.6f, PanelLook::gold());
}

void TrophyPage::render(JQuad * background)
{
    WResourceManager * resources = WResourceManager::Instance();
    const int page = mSelected / kPerPage, before = mMotion.moving() ? mFrom / kPerPage : page;
    const bool pan = before != page && background;
    JQuadPtr metal = resources->RetrieveTempQuad("trophy_metal.png");
    const float t = std::min(1.0f, mRest / kGrow);
    for (int pass = pan ? 1 : 0; pass >= 0; --pass)
    {
        const int shown = pass ? before : page;
        const float offset = !pan ? 0 : pass ? mMotion.shiftOfOld() : mMotion.shift();
        if (pan)
            ShelfMotion::wood(background, offset);
        if (background)
            ShelfMotion::plank(background, offset);
        JQuadPtr art = resources->RetrieveTempQuad(shown ? "trophy_art_2.png" : "trophy_art_1.png", TEXTURE_SUB_5551);
        if (metal.get())
            for (int i = shown * kPerPage; i < (shown + 1) * kPerPage && i < (int) mPlates.size(); ++i)
                renderPlate(i, art.get(), metal.get(), t, offset);
    }
    //the arrow under the chosen one
    float x = plateX(mSelected), y = arrowY(mSelected) + (pan ? mMotion.shift() : 0);
    if (!pan && mMotion.moving())
        mMotion.travel(x, y, plateX(mFrom), arrowY(mFrom));
    for (int i = 0; i < 5; ++i)
        JRenderer::GetInstance()->FillRect(x - i - 1, y + i, 2.0f * i + 2, 1, SCREEN_COLOR(255, 255, 226, 150));
    if (pan)
        ShelfMotion::mask(background);
    else if (mRest > 0.3f && !mMotion.moving()) //the pictures of the other case, while nothing moves: going there must not wait for them
        resources->RetrieveTempQuad(page ? "trophy_art_1.png" : "trophy_art_2.png", TEXTURE_SUB_5551);
    renderText();
}

//The plate under the shelf: what the chosen trophy is about
void TrophyPage::renderText()
{
    using namespace PanelLook;
    const Trophy& trophy = kTrophies[mSelected];
    const Plate& plate = mPlates[mSelected];
    const float left = 14, right = SCREEN_WIDTH_F - 14, width = 132;
    const PIXEL_TYPE pale = SCREEN_COLOR(255, 222, 212, 190);
    const int goal = plate.next ? plate.next : trophy.levels[2];

    write(_(trophy.name), left, 213, 1.2f, gold(), JGETEXT_LEFT, 280);
    write(with(_(trophy.how), thousands(goal)), left, 232, 0.95f, pale, JGETEXT_LEFT, 300);

    //right: how far the player is, or when it was won; under it, what it gives
    static const char * const metals[] = { "", "Bronze", "Silver", "Gold" };
    string status, note;
    const bool bar = plate.next > 1;
    if (bar)
        status = thousands(std::min(plate.have, plate.next)) + with(_(" of %s"), thousands(plate.next));
    else if (!plate.metal)
        status = _("Not won yet");
    else if (*trophy.option)
        status = plate.date.size() ? with(_("Won %s"), plate.date) : _("Won");
    else
        status = thousands(plate.have);

    if (!*trophy.option)
        note = !plate.metal ? _("Next: bronze") : plate.metal == 3 ? _("Gold won") :
            with(translateAs("%s won", "trophy"), _(metals[plate.metal])) + with(_("   Next: %s"), _(plate.metal == 1 ? "silver" : "gold"));
    else if (*trophy.prize)
        note = with(plate.metal ? _("Opened: %s") : plate.open ? _("Already open: %s") : _("Opens: %s"), _(trophy.prize));

    write(status, right, 213, 1, plate.metal && !bar ? gold() : pale, JGETEXT_RIGHT, width);
    float y = 232;
    if (bar)
    {
        JRenderer * r = JRenderer::GetInstance();
        r->FillRect(right - width, 229, width, 4, SCREEN_COLOR(190, 10, 8, 6));
        if (plate.have > 0)
            r->FillRect(right - width, 229, std::max(2.0f, width * std::min(1.0f, (float) plate.have / plate.next)), 4, gold());
        y = 236;
    }
    write(note, right, y, 0.85f, grey(), JGETEXT_RIGHT, width);
}
