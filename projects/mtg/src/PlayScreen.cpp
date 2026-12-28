/*
 * PlayScreen.cpp
 * "Play": the duel and everything it needs on one screen, and the other ways to play, a tab each
 */

#include "PrecompiledHeader.h"
#include "MenuSound.h"

#include "PlayScreen.h"
#include "DeckBoxes.h"
#include "AIPlayerUrza.h"
#include "BoosterOpening.h"
#include "GameApp.h"
#include "GameStateDraft.h"
#include "PlayerData.h"
#include "GameStateDuel.h"
#include "GameStateStory.h"
#include "DeckManager.h"
#include "DeckMetaData.h"
#include "FriendLink.h"
#include "Learning.h"
#include "MenuSheet.h"
#include "ModRules.h"
#include "Rules.h"
#include "SimplePopup.h"
#include "Challenges.h"
#include "Translate.h"
#include "UnlockProgress.h"

namespace
{
    string lowerCase(string s)
    {
        std::transform(s.begin(), s.end(), s.begin(), ::tolower);
        return s;
    }

    bool isUnlocked(Rules * rules)
    {
        return rules->unlockOption == INVALID_OPTION
            ? (rules->mUnlockOptionString.size() == 0 || options[rules->mUnlockOptionString].number != 0)
            : options[rules->unlockOption].number != 0;
    }

    //What each format is, in a few lines, and its numbers (those of its rules file): shown next to the list
    struct FormatText
    {
        const char * file;
        const char * text;
        const char * numbers;
    };
    const char * const kOwnDeck = "Life 20. Hand 7.\nYour own deck.";
    const char * const kMadeDeck = "Life 20. Hand 7.\nDeck made for you.";
    const FormatText kFormatTexts[] = {
        { "classic.txt", "Normal Magic: your deck against an opponent you choose.\n\nWins pay $ and bring challengers.", kOwnDeck },
        { "commander.txt", "Each deck is led by a commander: a legendary creature that waits outside the deck and can be cast again after it dies.", "Life 40. Hand 7.\nYour Commander deck." },
        { "falsegod.txt", "Your turn starts with a swap: you take a random card from the opponent's table and give them one of yours.", "Life 28. Hand 6.\n2 lands per turn.\nYour own deck." },
        { "hermit.txt", "Each turn a random land jumps from your deck onto the table, and you draw 2 cards instead of 1.", "Life 18. Hand 5.\nYour own deck." },
        { "blitzkrieg.txt", "Fast games: at the start of your turn you draw until you hold 8 cards.", "Life 20. Hand 8.\nYour own deck." },
        { "momir.txt", "You play with 60 basic lands. Once per turn, discard a card and spend X mana to get a random creature that costs X.", "Life 24. Hand 7.\nNo deck needed." },
        { "morinfen.txt", "Everything has a price: at the start of your turn you lose 1 life for each card you have on the table.", "Life 50. Hand 7.\nYour own deck." },
        { "paradise.txt", "Every land gives mana of any colour.", "Life 17. Hand 7.\nYour own deck." },
        { "random1.txt", "The game builds a 40-card deck of 1 random colour for each player. A new one every duel.", kMadeDeck },
        { "random2.txt", "The game builds a 40-card deck of 2 random colours for each player. A new one every duel.", kMadeDeck },
        { "random3.txt", "The game builds a 60-card deck of 3 random colours for each player. A new one every duel.", kMadeDeck },
        { "random5.txt", "The game builds a 60-card deck of any cards, all 5 colours, for each player. A new one every duel.", kMadeDeck },
        { "randomcommander.txt", "The game picks a random commander for each player and builds a deck in its colours.", "Life 40. Hand 7.\nDeck made for you." },
        { "randomcommanderfromfile.txt", "Like Random Commander, but the commanders come from your own list: User/commander/commander.txt.", "Life 40. Hand 7.\nDeck made for you." },
        { "setlimited.txt", "The game builds a 40-card deck for each player: 2 random colours, cards of 1 or 2 random sets.", kMadeDeck },
        { "stonehewer.txt", "Every creature that comes onto the table gets a free random equipment that costs no more than the creature.", "Life 15. Hand 8.\nYour own deck." },
        { "titania.txt", "You start with 2 creatures on the table. Each turn: 1 more card, 1 life less. A creature spell also gives a Thallid, other spells a Dryad Arbor.", "Life 25. Hand 6.\n2 lands per turn.\nYour own deck." },
        { "horde.txt", "The game builds a deck around one creature type (Elves, Goblins, Zombies...) for each player. Each turn a cheap creature jumps from your deck onto the table.", kMadeDeck },
    };
    const char * const kTournamentText = "Classic rules against several opponents you pick, one duel each.\n\nKnockout: lose once and you are out.\nDouble knockout: you may lose once.\nRound robin: everyone plays everyone.";

    const FormatText * formatText(const Rules * rules)
    {
        for (size_t i = 0; i < sizeof(kFormatTexts) / sizeof(kFormatTexts[0]); ++i)
            if (rules->isFile(kFormatTexts[i].file))
                return &kFormatTexts[i];
        return NULL;
    }

    //"Commander Format", "Momir Basic", "Mode Blitzkrieg": the bare name fits the list, and says as much
    string formatName(const Rules * rules)
    {
        string name = rules->displayName;
        if (name.compare(0, 5, "Mode ") == 0)
            name = name.substr(5);
        const char * const endings[] = { " Format", " Basic" };
        for (size_t i = 0; i < 2; ++i)
        {
            const string ending = endings[i];
            if (name.size() > ending.size() && name.compare(name.size() - ending.size(), ending.size(), ending) == 0)
                name = name.substr(0, name.size() - ending.size());
        }
        return name;
    }

    bool byName(const pair<string, int>& a, const pair<string, int>& b)
    {
        return lowerCase(a.first) < lowerCase(b.first);
    }
}

namespace
{
    //The tab "Learn": first the mini duels, the pages of campaigns/Learn to play
    const struct { const char * page; const char * name; const char * text; } kLessons[] = {
        { "attack", "1. Attack", "Your enemy has 2 life left. Attack with your bear and win the duel.\n\nAbout one minute." },
        { "mana", "2. Lands and creatures", "Play a land, and use its mana for your first creature.\n\nAbout one minute." },
        { "block", "3. Block", "A goblin attacks you. Put a creature in its way.\n\nAbout one minute." },
        { "spell", "4. Cast a spell", "A giant stands in front of your bear. A spell clears the way.\n\nAbout one minute." },
        { "flying", "5. Flying", "Your enemy attacks through the air. Read your cards: one of them can stop it.\n\nAbout one minute." },
        { "duel", "6. A whole duel", "You both have 10 life and a small deck. Everything together, from the first card to the last hit." }
    };
    const int kLessonCount = sizeof(kLessons) / sizeof(*kLessons);

    const int kTournament = -1; //the format that is not a rules file
    const float kLine = 36;
    const float kStartY = MenuSheet::kTop + 156, kStartHeight = 34;
    const float kChallenge = 65; //the height of one of the three

    float challengeY(int level)
    {
        return MenuSheet::kTop + level * (kChallenge + 0.5f);
    }

    enum
    {
        RANDOM_DECK = GameStateDuel::MENUITEM_RANDOM_PLAYER,
        NEW_DECK = GameStateDuel::MENUITEM_NEW_DECK,
        DECK_ORDER = GameStateDuel::MENUITEM_DECK_ORDER,
        RANDOM_OPPONENT = GameStateDuel::MENUITEM_RANDOM_AI,
        RANDOM_NOT_EASY = GameStateDuel::MENUITEM_RANDOM_AI_HARD,
        CHALLENGER = GameStateDuel::MENUITEM_CHALLENGER,
        EVIL_TWIN = GameStateDuel::MENUITEM_EVIL_TWIN
    };

    struct MatchText
    {
        int id;
        const char * name;
        const char * text;
    };
    const MatchText kMatches[] = {
        { CNOGMENU_ITEM_SINGLE_GAME, "Single Game", "One game decides." },
        { CNOGMENU_ITEM_BESTOF3, "Best of 3", "The first to win 2 games takes the match." },
        { CNOGMENU_ITEM_BESTOF5, "Best of 5", "The first to win 3 games takes the match." },
        { CNOGMENU_ITEM_BESTOF7, "Best of 7", "The first to win 4 games takes the match." },
        { CNOGMENU_ITEM_BESTOF13, "Best of 13", "The first to win 7 games takes the match." },
        { CNOGMENU_ITEM_DELTA2, "2 wins difference", "The first to be 2 wins ahead takes the match." },
        { CNOGMENU_ITEM_DELTA3, "3 wins difference", "The first to be 3 wins ahead takes the match." },
        { CNOGMENU_ITEM_CONSECUTIVE2, "2 in a row", "The first to win 2 games in a row takes the match." },
        { CNOGMENU_ITEM_CONSECUTIVE3, "3 in a row", "The first to win 3 games in a row takes the match." },
    };
    const MatchText kTournaments[] = {
        { CNOGMENU_ITEM_CONTINUE_TOURNAMENT, "Continue the saved one", "Go on with the tournament you left." },
        { CNOGMENU_ITEM_KO, "Knockout", "Lose once and you are out." },
        { CNOGMENU_ITEM_DOUBLEKO, "Double knockout", "You may lose once. The second time you are out." },
        { CNOGMENU_ITEM_ROUNDROBIN, "Round robin", "Everyone plays everyone. Most wins takes it." },
    };

    //What was chosen last. It is written when a duel starts, so it is still there the next time the game runs.
    //Commander decks and the others have nothing to do with each other: there is a deck and an opponent for each kind
    const char * const kChoicesFile = "duel_setup.txt";
    struct Choices
    {
        string owner; //the profile they belong to
        string format;
        int match, tournament;
        int deck[2], opponent[2];

        void load()
        {
            const string file = options.profileFile(kChoicesFile);
            if (owner == file)
                return;
            owner = file;
            format = "classic.txt";
            match = CNOGMENU_ITEM_SINGLE_GAME;
            tournament = CNOGMENU_ITEM_KO;
            deck[0] = deck[1] = 0;
            opponent[0] = opponent[1] = RANDOM_OPPONENT;
            string contents;
            if (!JFileSystem::GetInstance()->readIntoString(file, contents))
                return;
            std::stringstream stream(contents);
            string key, value;
            while (stream >> key >> value)
            {
                const int number = atoi(value.c_str());
                if (key == "format") format = value;
                else if (key == "match") match = number;
                else if (key == "tournament") tournament = number;
                else if (key == "deck") deck[0] = number;
                else if (key == "opponent") opponent[0] = number;
                else if (key == "commanderdeck") deck[1] = number;
                else if (key == "commanderopponent") opponent[1] = number;
            }
        }

        void save() const
        {
            std::ofstream file;
            if (!JFileSystem::GetInstance()->openForWrite(file, options.profileFile(kChoicesFile)))
                return;
            file << "format " << format << "\nmatch " << match << "\ntournament " << tournament
                << "\ndeck " << deck[0] << "\nopponent " << opponent[0]
                << "\ncommanderdeck " << deck[1] << "\ncommanderopponent " << opponent[1] << "\n";
            file.close();
        }
    };
    Choices gChoices;
    int gTab = 0; //the tab seen last, while the game runs
    string gStory; //and the story

    int unlockedOpponents()
    {
        return options[Options::CHEATMODEAIDECK].number ? 1000 : options[Options::AIDECKS_UNLOCKED].number;
    }

    //Urza waits for whoever completed every set. Never one of the random opponents
    bool isFinalBoss(int id)
    {
        return id == AIPlayerUrza::kDeck && options[Options::AWARD_ALLSETS].number;
    }

    struct Ahead
    {
        int step;
        DeckMetaData * mine, * theirs;
        DeckPanel * panel;
    };
    Ahead gAhead = { 0, NULL, NULL, NULL };
}

void PlayScreen::forgetAhead()
{
    SAFE_DELETE(gAhead.panel);
    gAhead.step = 0;
}

void PlayScreen::fetchAhead()
{
    switch (gAhead.step)
    {
    case 0: //which decks: the same as resolveDeck and resolveOpponent, without the lists
    {
        gChoices.load();
        DeckBoxes::load();
        Rules * rules = Rules::getRulesByFilename(gChoices.format == "tournament" ? "classic.txt" : gChoices.format);
        const bool commander = rules && rules->gamemode == GAME_TYPE_COMMANDER;
        const int deck = gChoices.deck[commander], opponent = gChoices.opponent[commander];
        gAhead.mine = ownDeck(deck, commander);
        const vector<int> recent = gAhead.mine || deck == RANDOM_DECK ? vector<int>() : DeckManager::RecentPlayerDecks();
        for (size_t i = 0; i < recent.size() && !gAhead.mine; ++i)
            gAhead.mine = ownDeck(recent[i], commander);
        std::ostringstream file;
        file << "ai/baka/deck" << opponent << ".txt";
        gAhead.theirs = opponent > 0 ? DeckManager::GetInstance()->getDeckMetaDataByFilename(file.str(), true) : NULL;
        if (gAhead.theirs)
            gAhead.theirs->mIsAI = true;
        gAhead.panel = NEW DeckPanel(CoverArt::CHECKED);
        break;
    }
    case 1:
        gAhead.panel->fetch(gAhead.theirs, true);
        break;
    case 2:
        gAhead.panel->update(true, 0.02f);
        if (!gAhead.panel->fetch(gAhead.mine, true))
            return;
        SAFE_DELETE(gAhead.panel);
        break;
    default:
        return;
    }
    ++gAhead.step;
}

bool PlayScreen::ready()
{
    const int level = mCursor[TAB_CHALLENGES];
    if (tab() == TAB_CHALLENGES)
    {
        mTheirs.fetch(opponentDeck(mChallenges.all[level].opponent), true);
        mMine.update(true, 0.02f);
        return mMine.fetch(challengeDeck(mUse[level]), true);
    }
    if (tab() != TAB_DUEL)
        return true;
    mTheirs.fetch(chosen(ROW_OPPONENT).deck, true);
    mMine.update(true, 0.02f);
    return mMine.fetch(chosen(ROW_DECK).deck, true);
}

PlayScreen::PlayScreen(GameApp * app) :
    mParent(app), mEngine(JGE::GetInstance()), mLeaving(false), mTab(0), mFirst(0), mFormat(0), mMatch(0), mDeck(0), mOpponent(0),
    mPremade(false), mSavedTournament(false), mList(NULL), mListRow(0), mPicked(false), mPickedId(0), mPopup(NULL)
{
    gChoices.load();
    mReadyMade = mDraftRead = mGiveUp = false;
    mCredits = 0;
    mPackOf = -1;
    mPackWait = 0;
    for (int i = 0; i < Challenge::LEVELS; ++i)
        mUse[i] = 0;
    if (!gAhead.step) //else that was done in the main menu, and what is known of the deck saves reading its file
        DeckBoxes::load();

    mTabs.push_back(TAB_DUEL);
    if (FriendTransport::isAvailable())
        mTabs.push_back(TAB_FRIEND);
    Rules * story = Rules::getRulesByFilename("story.txt");
    if (story && !story->hidden && isUnlocked(story))
        mTabs.push_back(TAB_STORY);
    mTabs.push_back(TAB_CHALLENGES);
    mTabs.push_back(TAB_DRAFT);
    mTabs.push_back(TAB_LEARN);
    for (size_t i = 0; i < mTabs.size(); ++i)
        if (mTabs[i] == gTab)
            mTab = i;
    for (int i = 0; i < TAB_COUNT; ++i)
        mCursor[i] = 0;
    mCursor[TAB_DUEL] = ROW_START;
    listStories();
    mCursorY = tab() == TAB_DUEL ? kStartY : tab() == TAB_CHALLENGES ? challengeY(mCursor[tab()]) : MenuSheet::rowY(mCursor[tab()]);

    if (unlockedOpponents() >= 2)
    {
        Tournament saved;
        mSavedTournament = saved.checkTournamentFile(false);
    }
    listFormats();
    for (size_t i = 0; i < mFormats.size(); ++i)
        if (gChoices.format == (mFormats[i].id == kTournament ? string("tournament") : lowerCase(Rules::RulesList[mFormats[i].id]->filename)))
            mFormat = i;
    formatChanged();
    openChallenges();
    openDraft();
}

PlayScreen::~PlayScreen()
{
    SAFE_DELETE(mList);
    SAFE_DELETE(mPopup);
}

//The stories, when their tab is seen for the first time
void PlayScreen::listStories()
{
    if (tab() != TAB_STORY)
        return;
    if (mStories.empty())
        mStories = GameStateStory::stories();
    for (size_t i = 0; i < mStories.size(); ++i)
        if (mStories[i] == gStory)
            mCursor[TAB_STORY] = (int) i;
}

Rules * PlayScreen::rules() const
{
    const int id = mFormats[mFormat].id;
    return id == kTournament ? Rules::getRulesByFilename("classic.txt") : Rules::RulesList[id];
}

bool PlayScreen::isTournament() const { return mFormats[mFormat].id == kTournament; }
bool PlayScreen::isCommander() const { return rules()->gamemode == GAME_TYPE_COMMANDER; }
bool PlayScreen::hasMatches() const { return rules()->gamemode == GAME_TYPE_CLASSIC || isCommander(); }
bool PlayScreen::picksDecks() const { return rules()->canChooseDeck(); }

bool PlayScreen::enabled(int row) const
{
    switch (row)
    {
    case ROW_MATCH:
        return hasMatches();
    case ROW_DECK:
        return picksDecks() && mMatch != CNOGMENU_ITEM_CONTINUE_TOURNAMENT;
    case ROW_OPPONENT:
        return picksDecks() && !isTournament();
    }
    return true;
}

//Classic comes first, then the tournaments, then the others by name
void PlayScreen::listFormats()
{
    vector<pair<string, int> > others;
    int classic = -1;
    for (size_t i = 0; i < Rules::RulesList.size(); ++i)
    {
        Rules * rules = Rules::RulesList[i];
        if (rules->hidden || !isUnlocked(rules) || rules->gamemode == GAME_TYPE_STORY)
            continue;
        if (classic < 0 && rules->isFile("classic.txt"))
            classic = (int) i;
        else
            others.push_back(make_pair(formatName(rules), (int) i));
    }
    std::sort(others.begin(), others.end(), byName);
    if (classic >= 0)
        others.insert(others.begin(), make_pair(formatName(Rules::RulesList[classic]), classic));
    for (size_t i = 0; i < others.size(); ++i)
    {
        const FormatText * text = formatText(Rules::RulesList[others[i].second]);
        mFormats.push_back(Option(others[i].second, others[i].first, text ? text->text : "", text ? text->numbers : ""));
        if (others[i].second == classic && unlockedOpponents() >= 2)
            mFormats.push_back(Option(kTournament, "Tournament", kTournamentText, kOwnDeck));
    }
}

void PlayScreen::listMatches()
{
    mMatches.clear();
    if (isTournament())
    {
        for (size_t i = mSavedTournament ? 0 : 1; i < sizeof(kTournaments) / sizeof(kTournaments[0]); ++i)
            mMatches.push_back(Option(kTournaments[i].id, kTournaments[i].name, kTournaments[i].text));
    }
    else if (hasMatches())
    {
        for (size_t i = 0; i < sizeof(kMatches) / sizeof(kMatches[0]); ++i)
            mMatches.push_back(Option(kMatches[i].id, kMatches[i].name, kMatches[i].text));
    }
    if (mMatches.empty())
        mMatches.push_back(Option(CNOGMENU_ITEM_SINGLE_GAME, kMatches[0].name, kMatches[0].text));
    const int wanted = isTournament() ? gChoices.tournament : gChoices.match;
    mMatch = mMatches[0].id;
    for (size_t i = 0; i < mMatches.size(); ++i)
        if (mMatches[i].id == wanted)
            mMatch = wanted;
}

void PlayScreen::formatChanged()
{
    listMatches();
    mDecks.clear();
    mOpponents.clear();
    if (picksDecks())
    {
        resolveDeck();
        resolveOpponent();
    }
}

//One of the player's decks, if it can be played in this format
DeckMetaData * PlayScreen::ownDeck(int id, bool commander)
{
    if (id <= 0)
        return NULL;
    std::ostringstream file, stats;
    file << options.profileFile() << "/deck" << id << ".txt";
    DeckMetaData * deck = DeckManager::GetInstance()->getDeckMetaDataByFilename(file.str(), false);
    if (!deck || deck->isCommanderDeck() != commander)
        return NULL;
    stats << "stats/player_deck" << id << ".txt";
    deck->mStatsFilename = options.profileFile(stats.str());
    deck->mIsAI = false;
    return deck;
}

//An opponent the player can meet in this format
DeckMetaData * PlayScreen::opponentDeck(int id) const
{
    if (id <= 0 || (id > unlockedOpponents() && !isFinalBoss(id)))
        return NULL;
    std::ostringstream file, stats;
    file << "ai/baka/deck" << id << ".txt";
    DeckMetaData * deck = DeckManager::GetInstance()->getDeckMetaDataByFilename(file.str(), true);
    if (!deck || deck->isCommanderDeck() != isCommander())
        return NULL;
    const vector<int> needed = deck->getUnlockRequirements();
    for (size_t i = 0; i < needed.size(); ++i)
        if (!options[needed[i]].number)
            return NULL;
    stats << "ai_baka_deck" << id;
    deck->mStatsFilename = stats.str();
    deck->mIsAI = true;
    if (deck->mPlayerDeck != statsFile())
    {
        deck->mPlayerDeck = statsFile();
        deck->Invalidate();
    }
    return deck;
}

//Where it is written how the player's deck did against each opponent
string PlayScreen::statsFile() const
{
    std::ostringstream file;
    file << "stats/player_deck" << (mDeck > 0 ? mDeck : 0) << ".txt";
    return options.profileFile(file.str());
}

void PlayScreen::resolveDeck()
{
    const int wanted = gChoices.deck[isCommander()];
    mPremade = false;
    mDeck = 0;
    if (ownDeck(wanted))
        mDeck = wanted;
    if (!mDeck && wanted != RANDOM_DECK)
    {
        const vector<int> recent = DeckManager::RecentPlayerDecks();
        for (size_t i = 0; i < recent.size() && !mDeck; ++i)
            if (ownDeck(recent[i]))
                mDeck = recent[i];
    }
    if (mDeck)
        return;
    //the whole list is only needed here. It sets mPremade when the player has no deck for this format
    const vector<Option>& all = decks();
    for (size_t i = 0; i < all.size(); ++i)
    {
        if (all[i].id == wanted)
            mDeck = wanted;
        else if (all[i].deck && !mDeck)
            mDeck = all[i].id;
    }
}

void PlayScreen::resolveOpponent()
{
    const int wanted = gChoices.opponent[isCommander()];
    mOpponent = RANDOM_OPPONENT;
    if (opponentDeck(wanted) || wanted == RANDOM_NOT_EASY
        || (wanted == CHALLENGER && hasMatches() && UnlockProgress::challenger(rules()->gamemode))
        || (wanted == EVIL_TWIN && options[Options::EVILTWIN_MODE_UNLOCKED].number))
        mOpponent = wanted;
}

const vector<PlayScreen::Option>& PlayScreen::decks()
{
    if (mDecks.size())
        return mDecks;
    const GameType type = rules()->gamemode;
    vector<DeckMetaData *> list = GameState::BuildDeckList(options.profileFile(), "", NULL, 0, type);
    mPremade = list.empty();
    if (mPremade)
        list = GameState::BuildDeckList("player/premade", "", NULL, 0, type);
    else if (list.size() > 1)
        mDecks.push_back(Option(RANDOM_DECK, "Random", "Play with a random deck."));
    for (size_t i = 0; i < list.size(); ++i)
        mDecks.push_back(Option(list[i]->getDeckId(), list[i]->getName(), "", "", list[i]));
    if (gModRules.general.hasDeckEditor())
        mDecks.push_back(Option(NEW_DECK, mPremade ? "Create your Deck!" : "New Deck...",
            mPremade ? "Highly recommended to get the full Wagic experience!" : "Create a new deck to play with."));
    return mDecks;
}

const vector<PlayScreen::Option>& PlayScreen::opponents()
{
    if (mOpponents.size())
        return mOpponents;
    const GameType type = rules()->gamemode;
    if (hasMatches() && UnlockProgress::challenger(type))
        mOpponents.push_back(Option(CHALLENGER, "Challenger", "A locked opponent is waiting for you. Beat them and they join your opponents. You also get a copy of their deck."));
    if (DeckMetaData * boss = opponentDeck(AIPlayerUrza::kDeck))
        mOpponents.push_back(Option(AIPlayerUrza::kDeck, boss->getName(), "", "", boss));
    mOpponents.push_back(Option(RANDOM_OPPONENT, "Random", "Any of your opponents."));
    mOpponents.push_back(Option(RANDOM_NOT_EASY, "Random (Not easy)", "Selects a random AI deck with hard or normal difficulty."));
    if (options[Options::EVILTWIN_MODE_UNLOCKED].number)
        mOpponents.push_back(Option(EVIL_TWIN, "Evil Twin", "Can you defeat yourself?"));
    const vector<DeckMetaData *> list = GameState::BuildOpponentList(statsFile(), unlockedOpponents(), type);
    for (size_t i = 0; i < list.size(); ++i)
        mOpponents.push_back(Option(list[i]->getDeckId(), list[i]->getName(), "", "", list[i]));
    return mOpponents;
}

const vector<PlayScreen::Option>& PlayScreen::optionsOf(int row)
{
    return row == ROW_FORMAT ? mFormats : row == ROW_MATCH ? mMatches : row == ROW_DECK ? decks() : opponents();
}

int PlayScreen::idOf(int row) const
{
    return row == ROW_FORMAT ? mFormats[mFormat].id : row == ROW_MATCH ? mMatch : row == ROW_DECK ? mDeck : mOpponent;
}

//What a line says. The lists of decks are not made for this: only the deck in question is looked up
PlayScreen::Option PlayScreen::chosen(int row)
{
    if (!enabled(row))
    {
        if (row == ROW_MATCH)
            return Option(0, "Single Game", "This format is always played as one game.");
        if (!picksDecks())
            return Option(0, "Made by the game", "In this format the game makes a deck for each player.");
        if (row == ROW_OPPONENT && mMatch != CNOGMENU_ITEM_CONTINUE_TOURNAMENT)
            return Option(0, "Picked next", "You pick the opponents of the tournament on the next screen.");
        return Option(0, "From the saved one", "The tournament goes on as you left it.");
    }
    if (row == ROW_FORMAT)
        return mFormats[mFormat];
    if (row == ROW_DECK && !mDeck)
        return Option(0, "No deck yet", isCommander() ? "You need a deck led by a commander. Make one in the deck editor." : "Make a deck in the deck editor.");
    DeckMetaData * deck = row == ROW_DECK && !mPremade ? ownDeck(mDeck) : row == ROW_OPPONENT ? opponentDeck(mOpponent) : NULL;
    if (deck)
        return Option(deck->getDeckId(), deck->getName(), "", "", deck);
    const vector<Option>& all = optionsOf(row);
    for (size_t i = 0; i < all.size(); ++i)
        if (all[i].id == idOf(row))
            return all[i];
    return all[0];
}

void PlayScreen::choose(int row, int id)
{
    const int kind = isCommander();
    switch (row)
    {
    case ROW_FORMAT:
        for (size_t i = 0; i < mFormats.size(); ++i)
            if (mFormats[i].id == id)
                mFormat = i;
        gChoices.format = isTournament() ? "tournament" : lowerCase(rules()->filename);
        formatChanged();
        break;
    case ROW_MATCH:
        mMatch = id;
        (isTournament() ? gChoices.tournament : gChoices.match) = id;
        break;
    case ROW_DECK:
        mDeck = gChoices.deck[kind] = id;
        mOpponents.clear(); //their difficulty depends on the deck
        break;
    case ROW_OPPONENT:
        mOpponent = gChoices.opponent[kind] = id;
        break;
    }
}

//Left and right: the one before or after it in the list
void PlayScreen::step(int row, int by)
{
    if (row == ROW_START || !enabled(row))
        return;
    const vector<Option>& all = optionsOf(row);
    const int count = (int) all.size();
    int at = 0;
    for (int i = 0; i < count; ++i)
        if (all[i].id == idOf(row))
            at = i;
    do
        at = (at + by + count) % count;
    while (all[at].id == NEW_DECK && count > 1);
    if (all[at].id != NEW_DECK)
        choose(row, all[at].id);
}

void PlayScreen::openList(int row)
{
    static const char * const titles[] = { "Choose a Format", "Choose a Match", "Choose a Deck", "Choose an Opponent" };
    SAFE_DELETE(mList);
    mListRow = row;
    mPicked = false;
    mList = NEW DeckMenu(row, this, Fonts::OPTION_FONT, row == ROW_MATCH && isTournament() ? "Choose a Tournament" : titles[row], 0, true, row == ROW_OPPONENT);
    const vector<Option>& all = optionsOf(row);
    if (row == ROW_DECK)
    {
        mList->enableDisplayDetailsOverride();
        mList->showDeckBoxes();
        if (!mPremade && all.size() > 2)
            mList->setOrderButton(OptionDeckOrder::name(options[Options::SORTINGDECKS].number), DECK_ORDER);
    }
    else if (row == ROW_OPPONENT)
        mList->setSubtitle(_("Your deck: ") + _(chosen(ROW_DECK).name));
    //Each entry goes by its place in the list: the numbers of the decks could be those of something else
    for (size_t i = 0; i < all.size(); ++i)
    {
        mList->Add((int) i + 1, all[i].name, _(all[i].text), all[i].id == idOf(row), all[i].deck);
        if (all[i].note.size())
            mList->setNote((int) i + 1, all[i].note);
    }
}

void PlayScreen::ButtonPressed(int, int controlId)
{
    mPicked = true; //the list is still at work: see handlePick
    mPickedId = controlId;
}

void PlayScreen::handlePick()
{
    mPicked = false;
    const int row = mListRow;
    if (mPickedId == kInfoMenuID)
    {
        if (mList->showDetailsScreen())
            openDetails(mList->getSelectedDeck());
        return;
    }
    if (mPickedId == DECK_ORDER)
    {
        options[Options::SORTINGDECKS] = GameOption((options[Options::SORTINGDECKS].number + 1) % OptionDeckOrder::NB_ORDERS);
        options.save();
        mDecks.clear();
        openList(row);
        return;
    }
    const vector<Option>& all = optionsOf(row);
    if (mPickedId > 0 && mPickedId <= (int) all.size())
    {
        const int id = all[mPickedId - 1].id;
        if (id == NEW_DECK)
        {
            openEditor();
            return;
        }
        choose(row, id);
    }
    SAFE_DELETE(mList);
}

void PlayScreen::openDetails(DeckMetaData * deck)
{
    if (!deck)
        return;
    SAFE_DELETE(mPopup);
    mPopup = NEW SimplePopup(0, this, Fonts::MAIN_FONT, "Detailed Information", deck, MTGCollection());
}

void PlayScreen::startStory(const string& folder, const string& page)
{
    mParent->players[0] = PLAYER_TYPE_HUMAN;
    mParent->players[1] = PLAYER_TYPE_CPU;
    mParent->rules = Rules::getRulesByFilename("story.txt");
    mParent->gameType = mParent->rules->gamemode;
    mParent->story = folder;
    mParent->storyPage = page;
    mParent->storyAlone = false;
    leaveTo(GAME_STATE_STORY);
}

void PlayScreen::leaveTo(int state)
{
    mLeaving = true;
    mParent->menuPlace = GameApp::MENU_PLACE_PLAY;
    mParent->DoTransition(TRANSITION_FADE, state);
}

void PlayScreen::openEditor()
{
    leaveTo(GAME_STATE_DECK_VIEWER);
}

void PlayScreen::start()
{
    DuelSetup setup;
    setup.valid = true;
    setup.match = mMatch;
    if (picksDecks() && mMatch != CNOGMENU_ITEM_CONTINUE_TOURNAMENT)
    {
        if (!mDeck)
        {
            openList(ROW_DECK);
            return;
        }
        if (mDeck == RANDOM_DECK)
        {
            vector<int> some;
            for (size_t i = 0; i < decks().size(); ++i)
                if (decks()[i].deck)
                    some.push_back(decks()[i].id);
            setup.deckId = some[rand() % some.size()];
        }
        else
            setup.deckId = mDeck;
        setup.premade = mPremade;
        if (!mPremade)
            DeckManager::MarkPlayerDeckUsed(setup.deckId);

        setup.opponent = mOpponent;
        if (mOpponent == CHALLENGER)
            setup.opponent = UnlockProgress::challenger(rules()->gamemode);
        else if (!isTournament() && (mOpponent == RANDOM_OPPONENT || mOpponent == RANDOM_NOT_EASY))
        {
            vector<int> some, notEasy;
            for (size_t i = 0; i < opponents().size(); ++i)
            {
                DeckMetaData * deck = opponents()[i].deck;
                if (!deck || isFinalBoss(opponents()[i].id))
                    continue;
                some.push_back(opponents()[i].id);
                if (mOpponent != RANDOM_NOT_EASY)
                    continue;
                deck->LoadStats();
                if (deck->getDifficulty() != EASY)
                    notEasy.push_back(opponents()[i].id);
            }
            if (notEasy.size())
                some = notEasy;
            setup.opponent = some.size() ? some[rand() % some.size()] : 0; //0: the duel takes any deck
        }
    }
    gChoices.save();
    mParent->duelSetup = setup;
    mParent->rules = rules();
    mParent->gameType = mParent->rules->gamemode;
    mParent->players[0] = PLAYER_TYPE_HUMAN;
    mParent->players[1] = PLAYER_TYPE_CPU;
    leaveTo(GAME_STATE_DUEL);
}

//The challenges, when their tab is seen for the first time. New ones are made from the cards the player has
void PlayScreen::openChallenges()
{
    if (tab() != TAB_CHALLENGES || mOwnDecks.size() || mUnread.size())
        return;
    if (!mChallenges.complete())
    {
        MTGDeck collection(options.profileFile(PLAYER_COLLECTION), MTGCollection());
        mChallenges.fill(CardFacts(&collection));
        mChallenges.save();
    }
    const vector<DeckMetaData *> list = GameState::BuildDeckList(options.profileFile(), "", NULL, 0, GAME_TYPE_CLASSIC);
    const vector<int> recent = DeckManager::RecentPlayerDecks();
    for (size_t i = 0; i < recent.size(); ++i)
        for (size_t j = 0; j < list.size(); ++j)
            if (list[j]->getDeckId() == recent[i])
                mUnread.push_back(recent[i]);
    for (size_t j = 0; j < list.size(); ++j)
        if (std::find(mUnread.begin(), mUnread.end(), list[j]->getDeckId()) == mUnread.end())
            mUnread.push_back(list[j]->getDeckId());
    mReadyMade = mUnread.empty();
    if (mReadyMade)
    {
        const vector<DeckMetaData *> some = GameState::BuildDeckList("player/premade", "", NULL, 0, GAME_TYPE_CLASSIC);
        for (size_t j = 0; j < some.size(); ++j)
            mUnread.push_back(some[j]->getDeckId());
    }
    readDecks(1);
}

//Which decks go with which challenge. Reading them takes a moment on the PSP, so it is done one after the other
void PlayScreen::readDecks(size_t howMany)
{
    for (; howMany && mUnread.size(); --howMany)
    {
        OwnDeck deck;
        deck.id = mUnread[0];
        mUnread.erase(mUnread.begin());
        std::ostringstream file;
        file << (mReadyMade ? string("player/premade") : options.profileFile()) << "/deck" << deck.id << ".txt";
        for (int i = 0; i < Challenge::LEVELS; ++i)
        {
            deck.fits[i] = mChallenges.all[i].fits(file.str());
            if (deck.fits[i] && !mUse[i])
                mUse[i] = deck.id;
        }
        mOwnDecks.push_back(deck);
    }
}

DeckMetaData * PlayScreen::challengeDeck(int id) const
{
    if (id <= 0)
        return NULL;
    std::ostringstream file;
    file << (mReadyMade ? string("player/premade") : options.profileFile()) << "/deck" << id << ".txt";
    DeckMetaData * deck = DeckManager::GetInstance()->getDeckMetaDataByFilename(file.str(), false);
    if (deck)
        deck->mIsAI = false;
    return deck;
}

//Left and right: only the decks that fit
void PlayScreen::stepDeck(int level, int by)
{
    readDecks(mUnread.size());
    const int count = (int) mOwnDecks.size();
    int at = -1;
    for (int i = 0; i < count; ++i)
        if (mOwnDecks[i].id == mUse[level])
            at = i;
    if (at < 0)
        return;
    do
        at = (at + by + count) % count;
    while (!mOwnDecks[at].fits[level]);
    mUse[level] = mOwnDecks[at].id;
}

void PlayScreen::swapChallenge(int level)
{
    MTGDeck collection(options.profileFile(PLAYER_COLLECTION), MTGCollection());
    mChallenges.swap(level, CardFacts(&collection));
    mChallenges.save();
    readDecks(mUnread.size());
    mUse[level] = 0;
    mUnread.clear();
    for (size_t i = 0; i < mOwnDecks.size(); ++i)
        mUnread.push_back(mOwnDecks[i].id);
    mOwnDecks.clear();
    readDecks(mUnread.size());
}

void PlayScreen::startChallenge(int level)
{
    readDecks(mUnread.size());
    if (!mUse[level])
    {
        openEditor(); //no deck fits yet
        return;
    }
    DuelSetup setup;
    setup.valid = true;
    setup.match = CNOGMENU_ITEM_SINGLE_GAME;
    setup.deckId = mUse[level];
    setup.premade = mReadyMade;
    setup.opponent = mChallenges.all[level].opponent; //0: any
    if (!mReadyMade)
        DeckManager::MarkPlayerDeckUsed(setup.deckId);
    mParent->duelSetup = setup;
    mParent->rules = Rules::getRulesByFilename("classic.txt");
    mParent->gameType = mParent->rules->gamemode;
    mParent->players[0] = PLAYER_TYPE_HUMAN;
    mParent->players[1] = PLAYER_TYPE_CPU;
    leaveTo(GAME_STATE_DUEL);
}

PlayScreen::Result PlayScreen::updateChallenges(int key)
{
    const int level = mCursor[TAB_CHALLENGES];
    if (key == JGE_BTN_LEFT || key == JGE_BTN_RIGHT)
        stepDeck(level, key == JGE_BTN_RIGHT ? 1 : -1);
    else if (key == JGE_BTN_OK)
        startChallenge(level);
    else if (key == JGE_BTN_PRI)
        swapChallenge(level);
    else
        readDecks(1);
    return STAY;
}

//The three challenges on the left. On the right, who plays whom in the one under the cursor
void PlayScreen::renderChallenges()
{
    using namespace PanelLook;
    JRenderer * r = JRenderer::GetInstance();
    const int selected = mCursor[TAB_CHALLENGES];
    const float left = MenuSheet::kLeft, wide = MenuSheet::kListWidth;
    char text[64];
    for (int i = 0; i < Challenge::LEVELS; ++i)
        SimpleMenu::RenderPanel(left, challengeY(i), wide, kChallenge);
    SimpleMenu::RenderHighlight(left + 3, mCursorY + 3, wide - 6, kChallenge - 6);
    for (int i = 0; i < Challenge::LEVELS; ++i)
    {
        const Challenge& it = mChallenges.all[i];
        const float y = challengeY(i);
        write(it.levelName(), left + 12, y + 7, 1.1f, gold());
        snprintf(text, sizeof(text), "+$%i", it.reward());
        write(text, left + wide - 12, y + 7, 1.05f, gold(), JGETEXT_RIGHT);
        paragraph(it.text(), left + 12, y + 22, wide - 24, y + 63);
        if (it.counts())
        {
            r->FillRect(left + 12, y + kChallenge - 9, wide - 24, 3, SCREEN_COLOR(255, 70, 64, 50));
            r->FillRect(left + 12, y + kChallenge - 9, (wide - 24) * it.done / it.goal, 3, gold());
        }
    }

    const Challenge& it = mChallenges.all[selected];
    const float x = MenuSheet::kInfoX, y = MenuSheet::kTop, width = MenuSheet::kInfoWidth;
    SimpleMenu::RenderPanel(x, y, width, MenuSheet::kHeight);
    write(it.hint(), x + 12, y + 11, 1.05f, white(), JGETEXT_LEFT, width - 24);
    string state;
    if (it.counts())
    {
        snprintf(text, sizeof(text), _("%i of %i so far").c_str(), it.done, it.goal);
        state = text;
    }
    else if (it.tries)
    {
        snprintf(text, sizeof(text), _(it.tries == 1 ? "Tried once" : "Tried %i times").c_str(), it.tries);
        state = text;
    }
    else
        state = _("Not tried yet");
    write(state, x + 12, y + 28, 1.05f, grey(), JGETEXT_LEFT, width - 24);
    r->FillRect(x + 12, y + 49, width - 24, 1, SCREEN_COLOR(160, 92, 84, 66));

    DeckMetaData * mine = challengeDeck(mUse[selected]);
    if (mine)
        renderSide(mMine, Option(mine->getDeckId(), mine->getName(), "", "", mine), x + width * 0.27f);
    else
        renderSide(mMine, Option(0, mUnread.size() ? "" : _("No deck fits yet")), x + width * 0.27f);
    DeckMetaData * theirs = it.opponent ? opponentDeck(it.opponent) : NULL;
    renderSide(mTheirs, Option(it.opponent, theirs ? theirs->getName() : _("Any opponent"), "", "", theirs), x + width * 0.73f);
    write(_("vs"), x + width / 2, y + 94, 1.2f, gold(), JGETEXT_CENTER);
    if (!mine && mUnread.empty())
        write(_("You own enough cards to build one."), x + width / 2, y + 172, 1.05f, grey(), JGETEXT_CENTER, width - 24);

    int fitting = (int) mUnread.size();
    for (size_t i = 0; i < mOwnDecks.size(); ++i)
        if (mOwnDecks[i].fits[selected])
            ++fitting;
    MenuSheet::Hints hints;
    hints.add(JGE_BTN_OK, mine || mUnread.size() ? _("Start") : _("Build a deck"));
    if (mine && fitting > 1)
        hints.add(JGE_BTN_LEFT, "").add(JGE_BTN_RIGHT, _("Deck"));
    hints.add(JGE_BTN_PRI, _("Swap challenge"));
    hints.back(_("Back"));
}

//Play > Draft: a set to begin with, or the draft that was begun
void PlayScreen::openDraft()
{
    if (tab() != TAB_DRAFT)
        return;
    mPackWait = 0;
    mGiveUp = false;
    if (mDraftRead)
        return;
    mDraftRead = true;
    mDraft.load(GameStateDraft::file());
    mCredits = PlayerData().credits;
}

void PlayScreen::pickDraft()
{
    const int line = mCursor[TAB_DRAFT];
    if (mDraft.stage == Draft::NONE)
    {
        if (mCredits < GameStateDraft::price())
            return;
        mParent->draftSet = Draft::kSets[line].id;
    }
    else if (line)
    {
        if (!mGiveUp)
        {
            mGiveUp = true;
            return;
        }
        GameStateDraft::keepCards(mDraft); //they were paid for
        Draft::remove(GameStateDraft::file());
        mDraft = Draft();
        mCursor[TAB_DRAFT] = 0;
        mGiveUp = false;
        return;
    }
    leaveTo(GAME_STATE_DRAFT);
}

void PlayScreen::renderDraft()
{
    using namespace PanelLook;
    JRenderer * r = JRenderer::GetInstance();
    const int line = mCursor[TAB_DRAFT];
    const bool begun = mDraft.stage != Draft::NONE;
    MenuSheet::panel();
    MenuSheet::highlight(mCursorY);
    if (begun)
    {
        MenuSheet::row(_("Continue your draft"), MenuSheet::rowY(0), !line);
        MenuSheet::row(_("Give it up"), MenuSheet::rowY(1), line == 1);
    }
    else
        for (int i = mFirst; i < Draft::kSetCount && i < mFirst + MenuSheet::kRows; ++i)
            MenuSheet::row(GameStateDraft::setName(Draft::kSets[i].id), MenuSheet::rowY(i - mFirst), i == line);
    if (!begun)
        MenuSheet::scrollbar(mFirst, Draft::kSetCount);

    MenuSheet::infoPanel();
    const string id = begun ? mDraft.set : Draft::kSets[line].id;
    const int set = setlist[id];
    if (mPackOf != set && mPackWait > 0.15f)
    {
        mPackOf = set;
        mPackPicture = BoosterOpening::pictureOf(id, false);
        if (mPackPicture.empty()) mPackPicture = "booster_blank.png";
    }
    const float x = MenuSheet::kInfoX, y = MenuSheet::kTop, width = MenuSheet::kInfoWidth, side = 84;
    write(GameStateDraft::setName(id), x + 12, y + 10, 1.4f, gold(), JGETEXT_LEFT, width - 24);
    if (mPackOf == set)
    {
        JQuadPtr picture = WResourceManager::Instance()->RetrieveTempQuad(mPackPicture);
        if (picture.get())
        {
            JQuad pack(picture->mTex, 0, 0, picture->mWidth, picture->mHeight);
            const float scale = MIN(side / picture->mWidth, 140 / picture->mHeight);
            const float center = x + width - 10 - side / 2, w = picture->mWidth * scale, h = picture->mHeight * scale;
            const bool blank = mPackPicture == "booster_blank.png"; //drawn in greys: coloured and labelled as in the shop
            const string name = id + " Booster";
            if (blank)
            {
                const int * foil = BoosterOpening::foilOf(name);
                pack.SetColor(SCREEN_COLOR(255, MIN(255, foil[0] * 5 / 4 + 14), MIN(255, foil[1] * 5 / 4 + 14), MIN(255, foil[2] * 5 / 4 + 14)));
            }
            r->RenderQuad(&pack, center - w / 2, y + 40, 0, scale, scale);
            if (blank)
                BoosterOpening::drawLabel(name, NULL, center, y + 40 + h * 0.06f, w, h / BoosterOpening::kHeight, 255);
        }
    }
    MenuSheet::Hints hints;
    float at = y + 36;
    const float room = width - side - 32;
    if (begun)
    {
        write(GameStateDraft::status(mDraft), x + 12, at, 1.05f, grey(), JGETEXT_LEFT, room);
        paragraph(line ? _("The cards you took stay yours. There is no prize.") : _("It goes on exactly where you left it."), x + 12, at + 22, room);
        if (line && mGiveUp)
            write(_("Press again to give up"), x + 12, y + 172, 1.1f, gold(), JGETEXT_LEFT, room);
        hints.add(JGE_BTN_OK, line ? _("Give up") : _("Continue"));
    }
    else
    {
        char text[96];
        const int cost = GameStateDraft::price();
        write(_(Draft::kSets[line].note), x + 12, at, 1.05f, grey(), JGETEXT_LEFT, room);
        paragraph(_("Take 45 cards from the packs that go round the table, build a deck of 40 and play three duels. You keep the cards."), x + 12, at + 22, room, y + 154);
        if (!cost)
            snprintf(text, sizeof(text), "%s", _("Your first draft is free").c_str());
        else if (mCredits < cost)
            snprintf(text, sizeof(text), _("$%i. You have $%i").c_str(), cost, mCredits);
        else
            snprintf(text, sizeof(text), "$%i", cost);
        write(text, x + 12, y + 172, 1.15f, mCredits < cost ? SCREEN_COLOR(255, 236, 120, 92) : gold(), JGETEXT_LEFT, room);
        if (mCredits >= cost)
            hints.add(JGE_BTN_OK, _("Begin"));
    }
    hints.back(_("Back"));
}

//How many lines the tab has
int PlayScreen::lines() const
{
    switch (tab())
    {
    case TAB_DUEL:
        return ROW_COUNT;
    case TAB_STORY:
        return (int) mStories.size();
    case TAB_CHALLENGES:
        return Challenge::LEVELS;
    case TAB_DRAFT:
        return mDraft.stage == Draft::NONE ? Draft::kSetCount : 2;
    case TAB_LEARN:
        return kLessonCount + Learning::COUNT;
    default:
        return 1;
    }
}

PlayScreen::Result PlayScreen::Update(float dt)
{
    if (mLeaving)
        return STAY;
    if (mPopup)
    {
        const JButton key = mEngine->ReadButton();
        if (key == JGE_BTN_SEC || key == JGE_BTN_CANCEL || key == JGE_BTN_OK)
        {
            MenuSound::play(MenuSound::BACK);
            SAFE_DELETE(mPopup);
        }
        return STAY;
    }
    if (mList)
    {
        mList->Update(dt);
        if (mPicked)
            handlePick();
        return STAY;
    }

    const JButton key = mEngine->ReadButton();
    const int before = mCursor[tab()];
    if (key == JGE_BTN_SEC)
    {
        MenuSound::play(MenuSound::BACK);
        return BACK;
    }
    if (key == JGE_BTN_PREV || key == JGE_BTN_NEXT)
    {
        mTab = (mTab + (key == JGE_BTN_NEXT ? 1 : mTabs.size() - 1)) % mTabs.size();
        gTab = tab();
        MenuSound::play(MenuSound::TAB);
        mFirst = 0;
        mCursor[tab()] = tab() == TAB_DUEL ? (int) ROW_START : 0;
        listStories();
        openChallenges();
        openDraft();
        mCursorY = tab() == TAB_DUEL ? kStartY : tab() == TAB_CHALLENGES ? challengeY(mCursor[tab()]) : MenuSheet::rowY(mCursor[tab()]);
        mPanel.update(false, 0);
        return STAY;
    }
    if ((key == JGE_BTN_UP || key == JGE_BTN_DOWN) && lines() > 1)
    {
        int& cursor = mCursor[tab()];
        do
            cursor = (cursor + (key == JGE_BTN_DOWN ? 1 : lines() - 1)) % lines();
        while (tab() == TAB_DUEL && !enabled(cursor));
        MenuSound::moved(before, cursor);
    }
    const int deck = mDeck, opponent = mOpponent;
    if (key == JGE_BTN_OK)
        MenuSound::play(MenuSound::CHOOSE);
    const int use = mUse[mCursor[TAB_CHALLENGES]], foe = mChallenges.all[mCursor[TAB_CHALLENGES]].opponent;
    const Result result = tab() == TAB_DUEL ? updateDuel(key) : tab() == TAB_CHALLENGES ? updateChallenges(key) : updateLines(key);
    if (key == JGE_BTN_LEFT || key == JGE_BTN_RIGHT)
    {
        if (deck != mDeck || opponent != mOpponent || (tab() == TAB_CHALLENGES && use != mUse[mCursor[tab()]]))
            MenuSound::play(MenuSound::CARD);
        else if (tab() == TAB_DUEL && mCursor[TAB_DUEL] != ROW_START)
            MenuSound::play(MenuSound::CHANGE);
    }
    else if (key == JGE_BTN_PRI && tab() == TAB_CHALLENGES)
        MenuSound::play(MenuSound::CARD);

    if (mCursor[tab()] < mFirst)
        mFirst = mCursor[tab()];
    if (tab() != TAB_DUEL && mCursor[tab()] >= mFirst + MenuSheet::kRows)
        mFirst = mCursor[tab()] - MenuSheet::kRows + 1;
    const int line = mCursor[tab()];
    const float y = tab() == TAB_CHALLENGES ? challengeY(line) : tab() != TAB_DUEL ? MenuSheet::rowY(line - mFirst) : line == ROW_START ? kStartY : MenuSheet::kTop + 6 + line * kLine;
    mCursorY += (y - mCursorY) * MIN(1.0f, 22 * dt);
    mPanel.update(line == before && deck == mDeck && opponent == mOpponent, dt);
    if (line != before && tab() == TAB_DUEL && (line == ROW_DECK || line == ROW_OPPONENT))
        mPanel.fetch(chosen(line).deck, true); //it was on the screen a moment ago
    if (line != before)
    {
        mGiveUp = false;
        mPackWait = 0;
    }
    mPackWait += dt;
    if (tab() == TAB_CHALLENGES)
    {
        mMine.update(use == mUse[line], dt);
        mTheirs.update(foe == mChallenges.all[line].opponent, dt);
        return result;
    }
    mMine.update(deck == mDeck, dt);
    mTheirs.update(opponent == mOpponent, dt);
    return result;
}

PlayScreen::Result PlayScreen::updateDuel(int key)
{
    const int row = mCursor[TAB_DUEL];
    if (key == JGE_BTN_LEFT || key == JGE_BTN_RIGHT)
        step(row, key == JGE_BTN_RIGHT ? 1 : -1);
    else if (key == JGE_BTN_OK)
    {
        if (row == ROW_START)
            start();
        else
            openList(row);
    }
    else if (key == JGE_BTN_CANCEL && (row == ROW_DECK || row == ROW_OPPONENT))
    {
        DeckMetaData * deck = chosen(row).deck;
        if (deck && (row == ROW_DECK || deck->getVictories() > 20)) //an opponent's deck is a secret until it was beaten often
            openDetails(deck);
    }
    return STAY;
}

PlayScreen::Result PlayScreen::updateLines(int key)
{
    if (tab() == TAB_LEARN && key == JGE_BTN_PRI)
    {
        options[Options::NOGUIDANCE].number = Learning::enabled() ? 1 : 0;
        options.save();
    }
    if (key != JGE_BTN_OK)
        return STAY;
    if (tab() == TAB_DRAFT)
        pickDraft();
    else if (tab() == TAB_FRIEND)
        leaveTo(GAME_STATE_FRIEND);
    else if (tab() == TAB_STORY)
    {
        if (mStories.empty())
            return STAY;
        gStory = mStories[mCursor[TAB_STORY]];
        startStory(gStory);
    }
    else if (tab() == TAB_LEARN && mCursor[TAB_LEARN] < kLessonCount)
        startStory("Learn to play", kLessons[mCursor[TAB_LEARN]].page); //campaigns/Learn to play
    return STAY;
}

void PlayScreen::Render()
{
    if (mPopup)
        mPopup->Render();
    else if (mList)
        mList->Render();
    else
    {
        MenuSheet::background();
        renderHeader();
        if (tab() == TAB_DUEL)
            renderDuel();
        else if (tab() == TAB_CHALLENGES)
            renderChallenges();
        else if (tab() == TAB_DRAFT)
            renderDraft();
        else
            renderLines();
    }
}

void PlayScreen::renderHeader()
{
    static const char * const all[] = { "Duel", "Friend", "Story", "Challenges", "Draft", "Learn" };
    const char * names[TAB_COUNT];
    for (size_t i = 0; i < mTabs.size(); ++i)
        names[i] = all[mTabs[i]];
    MenuSheet::tabs(_("Play"), names, (int) mTabs.size(), (int) mTab);
}

void PlayScreen::renderDuel()
{
    using namespace PanelLook;
    static const char * const labels[] = { "Format", "Match", "Your deck", "Opponent" };
    const int selected = mCursor[TAB_DUEL];
    const float x = MenuSheet::kLeft, width = MenuSheet::kListWidth;
    MenuSheet::panel();
    JRenderer * r = JRenderer::GetInstance();
    r->FillRect(x + 8, kStartY, width - 16, kStartHeight, SCREEN_COLOR(255, 74, 58, 30));
    const float inset = selected == ROW_START ? 8 : 4;
    SimpleMenu::RenderHighlight(x + inset, mCursorY, width - 2 * inset, selected == ROW_START ? kStartHeight : kLine - 2);
    for (int row = ROW_FORMAT; row < ROW_START; ++row)
    {
        const float y = MenuSheet::kTop + 6 + row * kLine;
        const bool usable = enabled(row);
        write(_(labels[row]), x + 14, y + 2, 0.95f, usable ? gold(190) : grey(120));
        write(_(chosen(row).name), x + 14, y + 15, 1.2f, usable ? MenuSheet::ink(row == selected) : grey(130), JGETEXT_LEFT, width - 28);
    }
    write(_("Start duel"), x + width / 2, kStartY + 9, 1.3f, selected == ROW_START ? white() : gold(), JGETEXT_CENTER, width - 30);

    SimpleMenu::RenderPanel(MenuSheet::kInfoX, MenuSheet::kTop, MenuSheet::kInfoWidth, MenuSheet::kHeight);
    MenuSheet::Hints hints;
    if (selected == ROW_START)
    {
        renderSummary();
        hints.add(JGE_BTN_OK, _("Start"));
    }
    else
    {
        const Option option = chosen(selected);
        const string text = DeckMenu::describe(option.name, _(option.text), option.deck);
        if (option.deck)
            mPanel.render(option.deck, _(option.name), text, true);
        else
            MenuSheet::info(_(option.name), _(option.note), text);
        hints.add(JGE_BTN_OK, _("List")).add(JGE_BTN_LEFT, "").add(JGE_BTN_RIGHT, _("Change"));
        if (option.deck && (selected == ROW_DECK || option.deck->getVictories() > 20))
            hints.add(JGE_BTN_CANCEL, _("Details"));
    }
    hints.back(_("Back"));
}

//Who plays whom: the two decks side by side
void PlayScreen::renderSummary()
{
    using namespace PanelLook;
    const float x = MenuSheet::kInfoX, y = MenuSheet::kTop, width = MenuSheet::kInfoWidth;
    write(_(mFormats[mFormat].name), x + 12, y + 10, 1.4f, gold(), JGETEXT_LEFT, width - 24);
    write(_(chosen(ROW_MATCH).name), x + 12, y + 31, 1.05f, grey(), JGETEXT_LEFT, width - 24);
    JRenderer::GetInstance()->FillRect(x + 12, y + 49, width - 24, 1, SCREEN_COLOR(160, 92, 84, 66));
    const Option theirs = chosen(ROW_OPPONENT);
    renderSide(mMine, chosen(ROW_DECK), x + width * 0.27f);
    renderSide(mTheirs, theirs, x + width * 0.73f);
    write(_("vs"), x + width / 2, y + 94, 1.2f, gold(), JGETEXT_CENTER);
    if (theirs.deck && mDeck > 0)
    {
        if (!theirs.deck->mStatsLoaded)
            theirs.deck->LoadStats();
        char record[64];
        if (theirs.deck->getGamesPlayed())
        {
            snprintf(record, sizeof(record), _("Won %i of %i").c_str(), theirs.deck->getVictories(), theirs.deck->getGamesPlayed());
            write(record, x + width / 2, y + 172, 1, grey(), JGETEXT_CENTER);
        }
    }
}

void PlayScreen::renderSide(DeckPanel& panel, const Option& side, float center)
{
    using namespace PanelLook;
    const float y = MenuSheet::kTop + 61;
    if (side.deck)
        panel.picture(side.deck, center - (side.deck->mIsAI ? 28 : 31.5f), y, true);
    else
    {
        JRenderer::GetInstance()->FillRect(center - 28, y, 56, 80, SCREEN_COLOR(255, 24, 24, 29));
        JRenderer::GetInstance()->DrawRect(center - 28, y, 56, 80, SCREEN_COLOR(255, 92, 84, 66));
        write("?", center, y + 27, 2, gold(170), JGETEXT_CENTER);
    }
    write(_(side.name), center, y + 88, 1.05f, white(), JGETEXT_CENTER, 112);
}

void PlayScreen::renderLines()
{
    using namespace PanelLook;
    const int selected = mCursor[tab()], count = lines();
    vector<string> names;
    string name, note, text, action;
    switch (tab())
    {
    case TAB_FRIEND:
        names.push_back(_("Play a friend"));
        text = _("A duel, a trade or a Winston draft with somebody who has this game too, each on their own screen.");
        action = _("Open");
        break;
    case TAB_STORY:
        for (int i = 0; i < count; ++i)
            names.push_back(mStories[i].substr(mStories[i].find_first_not_of("0123456789. "))); //"01.Where it all begins"
        if (count)
        {
            text = _("Duels that tell a story, one after the other. It goes on where you left it.");
            action = _("Open");
        }
        else
            name = _("No stories");
        break;
    default:
        for (int i = 0; i < kLessonCount; ++i)
            names.push_back(_(kLessons[i].name));
        for (int i = 0; i < Learning::COUNT; ++i)
            names.push_back(_(Learning::topic(i)[0]));
        for (int i = 2; selected >= kLessonCount && i <= 6; ++i)
        {
            name = _(Learning::topic(selected - kLessonCount)[1]);
            const string part = ButtonHints::text(Learning::topic(selected - kLessonCount)[i]);
            text += (text.size() && part.size() ? " " : "") + part;
        }
        if (selected < kLessonCount)
        {
            text = _(kLessons[selected].text);
            action = _("Start");
        }
    }

    MenuSheet::panel();
    if (names.size())
        MenuSheet::highlight(mCursorY);
    for (int i = mFirst; i < (int) names.size() && i < mFirst + MenuSheet::kRows; ++i)
        MenuSheet::row(names[i], MenuSheet::rowY(i - mFirst), i == selected);
    MenuSheet::scrollbar(mFirst, (int) names.size());
    SimpleMenu::RenderPanel(MenuSheet::kInfoX, MenuSheet::kTop, MenuSheet::kInfoWidth, MenuSheet::kHeight);
    MenuSheet::info(name.size() ? name : names[selected], note, text);

    MenuSheet::Hints hints;
    if (action.size())
        hints.add(JGE_BTN_OK, action);
    if (tab() == TAB_LEARN)
        hints.add(JGE_BTN_PRI, Learning::enabled() ? _("Turn tips off") : _("Turn tips on"));
    hints.back(_("Back"));
}
