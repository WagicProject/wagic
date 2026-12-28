#include "PrecompiledHeader.h"

#include "Learning.h"
#include "MenuSound.h"

#include "GameStateFriend.h"
#include "GameApp.h"
#include "GameOptions.h"
#include "MTGDeck.h"
#include "SimpleMenu.h"
#include "Translate.h"
#include "WFont.h"
#include "WResourceManager.h"
#include "PanelLook.h"
#include "DeckMetaData.h"
#include "OnlineDuel.h"
#include "Rules.h"
#include "CardTrade.h"
#include "WinstonScreen.h"

using namespace PanelLook;

namespace
{
    const unsigned int kBuild = 39; //goes up whenever two versions can't play together (38: hundreds of rules and cards repaired, a turn passed in one go)
    const size_t kLongestDeck = 59000; //in letters: the friend takes no longer one, and would wait for it for ever
    const char * const kFriendDeckFile = "friend_deck.txt";
    const int kDeckRows = 5;
    const float kRowHeight = 24;
    const int kMaxRows = 5;
    const char * const kGreetings[] = { "Hello!", "Ready when you are", "One moment", "Good game!" };

    //Four bars, as on a phone
    void renderBars(float x, float y, int ping, bool broken)
    {
        const int good = broken || ping < 0 ? 0 : ping > 450 ? 1 : ping > 250 ? 2 : ping > 130 ? 3 : 4;
        const PIXEL_TYPE color = good >= 3 ? SCREEN_COLOR(255, 140, 206, 120) : good == 2 ? gold() : SCREEN_COLOR(255, 230, 104, 78);
        for (int i = 0; i < 4; ++i)
            JRenderer::GetInstance()->FillRect(x + i * 6, y - 3 * (i + 1), 4, 3.0f * (i + 1), i < good ? color : SCREEN_COLOR(255, 74, 72, 70));
    }

    //Both need the same cards: the moves name them
    unsigned int buildNumber()
    {
        MTGAllCards * cards = MTGCollection();
        unsigned int sum = kBuild;
        sum = sum * 16777619u ^ (unsigned int) cards->totalCards();
        sum = sum * 16777619u ^ (unsigned int) cards->primitives.size();
        return sum;
    }
}


GameStateFriend::GameStateFriend(GameApp* parent) :
    GameState(parent, "friend"), mLink(NULL), mTrade(NULL), mWinston(NULL), mGreeting(0), mBannerTime(0), mTime(0), mHintX(0), mDeckAt(0), mDeckSent(false),
    mFriendDeckHere(false), mDecksListed(false)
{
    memset(mFriendInterruptOn, 0, sizeof(mFriendInterruptOn));
}

GameStateFriend::~GameStateFriend()
{
    SAFE_DELETE(mWinston);
    SAFE_DELETE(mTrade);
    SAFE_DELETE(mLink);
}

void GameStateFriend::Start()
{
    SAFE_DELETE(mWinston);
    SAFE_DELETE(mTrade);
    SAFE_DELETE(mLink);
    string name = FriendTransport::nickname();
    if (name.empty())
        name = _("Player");
    mLink = OnlineDuel::resumeLobby();
    if (!mLink)
    {
        if (FriendTransport * transport = FriendTransport::create())
            mLink = NEW FriendLink(transport, name, buildNumber(), (unsigned int) rand() ^ (unsigned int) JGEGetTime());
    }
    mLines.clear();
    mGreeting = 0;
    mBannerTime = mTime = 0;
    mDecks.clear();
    mDeckAt = 0;
    mDeckSent = mFriendDeckHere = mDecksListed = false;
    mEngine->ResetInput();
}

void GameStateFriend::End()
{
    SAFE_DELETE(mWinston);
    SAFE_DELETE(mTrade);
    SAFE_DELETE(mLink);
    mLines.clear();
}

void GameStateFriend::say(const string& message)
{
    mBanner = message;
    mBannerTime = 3.5f;
}

void GameStateFriend::addLine(bool mine, const string& text)
{
    if (mLines.size() >= NB_LINES)
        mLines.erase(mLines.begin());
    Line line;
    line.mine = mine;
    line.text = text;
    line.age = 0;
    mLines.push_back(line);
}

void GameStateFriend::pressed(JButton key)
{
    const bool back = key == JGE_BTN_SEC || key == JGE_BTN_MENU;
    switch (mLink->state())
    {
    case FriendLink::LOOKING:
    {
        if (back)
        {
            mParent->DoTransition(TRANSITION_FADE, GAME_STATE_MENU);
            return;
        }
        const vector<FriendLink::Friend>& friends = mLink->friends();
        if (friends.empty())
            return;
        size_t at = 0;
        for (size_t i = 0; i < friends.size(); ++i)
            if (friends[i].address == mChosen)
                at = i;
        const size_t from = at;
        if (key == JGE_BTN_UP && at > 0)
            --at;
        else if (key == JGE_BTN_DOWN && at + 1 < friends.size())
            ++at;
        mChosen = friends[at].address;
        MenuSound::moved((int) from, (int) at);
        if (key != JGE_BTN_OK)
            return;
        if (!mLink->isCompatible(friends[at]))
        {
            //The two can't play: one of them has an older game. Which one is not known here
            say(with(_("%s has another version of the game"), friends[at].name));
        }
        else if (friends[at].busy)
            say(with(_("%s is playing with someone else"), friends[at].name));
        else
            mLink->ask(friends[at].address);
        return;
    }
    case FriendLink::ASKING:
        if (back)
            mLink->leave();
        return;
    case FriendLink::ASKED:
        if (key == JGE_BTN_OK)
            mLink->accept();
        else if (back)
            mLink->decline();
        return;
    case FriendLink::CONNECTED:
        if (!mDecksListed) return;
        if (mWinston->active() && !(mTrade && mTrade->active())) //the receipt of a trade lies over a question that came meanwhile
        {
            mWinston->press(key);
            return;
        }
        if (key == JGE_BTN_CANCEL && !mDeckSent && !mFriendDeckHere && !(mTrade && (mTrade->active() || mTrade->invited())))
        {
            mWinston->open();
            return;
        }
        if (mTrade && (mTrade->active() || (key == JGE_BTN_PRI && !mDeckSent && !mFriendDeckHere)))
        {
            mTrade->press(key);
            return;
        }
        if (back && mTrade && mTrade->invited() && mTrade->supportsSeries())
            mTrade->decline();
        else if (back)
            mLink->leave();
        else if (mDeckSent || mDecks.empty() || (mTrade && mTrade->invited()))
            return;
        else if (key == JGE_BTN_UP && mDeckAt > 0)
        {
            --mDeckAt;
            MenuSound::play(MenuSound::MOVE);
        }
        else if (key == JGE_BTN_DOWN && mDeckAt + 1 < mDecks.size())
        {
            ++mDeckAt;
            MenuSound::play(MenuSound::MOVE);
        }
        else if ((key == JGE_BTN_LEFT && mDeckAt > 0) || (key == JGE_BTN_RIGHT && mDeckAt + 1 < mDecks.size())) //a page at once
        {
            mDeckAt = key == JGE_BTN_RIGHT ? std::min(mDeckAt + kDeckRows, mDecks.size() - 1) : mDeckAt > (size_t) kDeckRows ? mDeckAt - kDeckRows : 0;
            MenuSound::play(MenuSound::MOVE);
        }
        else if (key == JGE_BTN_OK)
            sendDeck();
        return;
    }
}

//The decks the player can bring to a duel against a friend
void GameStateFriend::listDecks()
{
    mDecks = BuildDeckList(options.profileFile(), "", NULL, 0, GAME_TYPE_CLASSIC);
    mDeckAt = 0;
    mDeckSent = mFriendDeckHere = false;
    memset(mFriendInterruptOn, 0, sizeof(mFriendInterruptOn));
}

//The friend's machine plays the same duel: it needs the cards of this deck, and when this player wants to be asked for an interrupt
void GameStateFriend::sendDeck()
{
    string cards;
    if (mDeckAt >= mDecks.size() || !JFileSystem::GetInstance()->readIntoString(mDecks[mDeckAt]->getFilename(), cards) || cards.empty() || cards.size() > kLongestDeck)
    {
        say(_("This deck can't be read"));
        return;
    }
    std::ostringstream message;
    message << "deck";
    for (int phase = 0; phase < NB_MTG_PHASES; ++phase)
        message << " " << options[Options::optionInterrupt(phase)].number;
    message << "\n" << cards;
    mLink->send(message.str());
    mDeckSent = true;
}

//The friend's deck: when they want to be asked for an interrupt, and the cards, kept in a file as the player's own decks are.
//Without it there is no duel, and the friend would wait for one
void GameStateFriend::keepFriendDeck(const string& message)
{
    const size_t end = message.find('\n');
    if (end == string::npos)
        return;
    std::istringstream settings(message.substr(0, end));
    int wanted = 0;
    for (int phase = 0; phase < 32 && (settings >> wanted); ++phase)
        mFriendInterruptOn[phase] = wanted;
    mFriendDeckHere = SavedFiles::write(options.profileFile(kFriendDeckFile), message.substr(end + 1));
    if (mFriendDeckHere)
        return;
    mLink->leave();
    say(_("Could not save. Check free space."));
}

bool GameStateFriend::ready() const
{
    return mFriendDeckHere && (mWinston && mWinston->active() ? mWinston->isReady() : mDeckSent);
}

void GameStateFriend::startDuel(unsigned int seed, int first)
{
    const bool draft = mWinston && mWinston->isReady();
    WResourceManager::Instance()->ClearUnlocked(); //the pictures of the draft are not needed in the duel
    OnlineDuel * duel = OnlineDuel::create(mLink); //the connection goes on in the duel
    mLink = NULL;
    const int me = duel->side();
    duel->series = mTrade && mTrade->supportsSeries();
    duel->seed = seed;
    duel->first = first;
    duel->draft = draft;
    if (draft)
    {
        duel->deckFile[me] = options.profileFile(WinstonScreen::deckFile());
        duel->deckFileSmall[me] = "winston_deck";
        mWinston->duelStarts(duel->wins[0], duel->wins[1]);
        SAFE_DELETE(mWinston);
    }
    else
    {
        duel->deckFile[me] = mDecks[mDeckAt]->getFilename();
        char small[64];
        sprintf(small, "player_deck%i", mDecks[mDeckAt]->getDeckId());
        duel->deckFileSmall[me] = small;
    }
    duel->deckFile[1 - me] = options.profileFile(kFriendDeckFile);
    duel->deckFileSmall[1 - me] = "friend_deck";
    for (int phase = 0; phase < NB_MTG_PHASES && phase < OnlineDuel::NB_PHASES; ++phase)
    {
        duel->interruptOn[me][phase] = options[Options::optionInterrupt(phase)].number;
        duel->interruptOn[1 - me][phase] = mFriendInterruptOn[phase];
    }
    mParent->gameType = GAME_TYPE_CLASSIC;
    //the rules of a classic duel
    mParent->rules = NULL;
    for (size_t i = 0; i < Rules::RulesList.size() && !mParent->rules; ++i)
    {
        string name = Rules::RulesList[i]->filename;
        std::transform(name.begin(), name.end(), name.begin(), ::tolower);
        if (name.size() >= 11 && name.compare(name.size() - 11, 11, "classic.txt") == 0)
            mParent->rules = Rules::RulesList[i];
    }
    for (size_t i = 0; i < Rules::RulesList.size() && !mParent->rules; ++i)
        if (Rules::RulesList[i]->gamemode == GAME_TYPE_CLASSIC && !Rules::RulesList[i]->hidden)
            mParent->rules = Rules::RulesList[i];
    mParent->players[0] = mParent->players[1] = PLAYER_TYPE_HUMAN;
    mParent->DoTransition(TRANSITION_FADE, GAME_STATE_DUEL);
}

void GameStateFriend::Update(float dt)
{
    mTime += dt;
    mBannerTime = std::max(0.0f, mBannerTime - dt);
    for (size_t i = 0; i < mLines.size(); ++i)
        mLines[i].age += dt;
    if (!mLink)
    {
        if (!OnlineDuel::instance()) //otherwise the duel is starting, with the connection
            mParent->DoTransition(TRANSITION_FADE, GAME_STATE_MENU);
        return;
    }

    const string friendName = mLink->friendName();
    const FriendLink::State before = mLink->state();
    mLink->update(JGEGetTime());
    if (before != FriendLink::CONNECTED && mLink->state() == FriendLink::CONNECTED)
        mLines.clear();
    mTip.say(Learning::leads() && !Learning::has(Learning::SAW_FRIEND) && mLink->state() == FriendLink::LOOKING ? "Here you meet a friend, who opens this place too. Then you duel, trade cards, or draft together." : NULL, true);
    mTip.update(dt);
    if (mTip.waits())
        while (const JButton key = mEngine->ReadButton())
            if (mTip.reads(key))
                Learning::done(Learning::SAW_FRIEND);
    //the one who accepts gets connected by a button, not in the update above: so this looks at the state itself
    if (mLink->state() != FriendLink::CONNECTED)
    {
        mDecksListed = false;
        SAFE_DELETE(mWinston);
    }
    else if (!mDecksListed)
    {
        listDecks();
        SAFE_DELETE(mTrade);
        mTrade = NEW CardTrade(*mLink);
        SAFE_DELETE(mWinston);
        mWinston = NEW WinstonScreen(*mLink);
        mDecksListed = true;
    }
    if (before != mLink->state() && (mLink->state() == FriendLink::ASKED || mLink->state() == FriendLink::CONNECTED))
        WResourceManager::Instance()->PlaySample("bonus.wav");
    switch (mLink->takeNews())
    {
    case FriendLink::NEWS_DECLINED:
        say(with(_("%s can't play now"), friendName));
        break;
    case FriendLink::NEWS_NO_ANSWER:
        say(with(_("%s did not answer"), friendName));
        break;
    case FriendLink::NEWS_LEFT:
        say(with(_("%s left"), friendName));
        break;
    default:
        break;
    }

    string message;
    while (mLink->state() == FriendLink::CONNECTED && mLink->receive(message))
        if (message.compare(0, 3, "wd ") == 0 && mWinston && mDecksListed)
        {
            //a question that crossed a deck or a trade on the way: both see the deck or the trade
            if (message.compare(3, 3, "ask") != 0 || (!mDeckSent && !mFriendDeckHere && !(mTrade && (mTrade->trading() || mTrade->invited()))))
                mWinston->receive(message.substr(3));
        }
        else if (message.compare(0, 5, "swap ") == 0 && mTrade && mDecksListed)
        {
            if (message.compare(5, 4, "join") == 0 && mWinston)
                mWinston->drop();
            if ((!mDeckSent && !mFriendDeckHere) || message == "swap v2" || message == "swap v1")
            {
                mTrade->receive(message.substr(5));
                finishTrade();
            }
        }
        else if (message.compare(0, 4, "say ") == 0 && message.size() == 5 && message[4] >= '0' && message[4] < '0' + NB_GREETINGS)
            addLine(false, _(kGreetings[message[4] - '0']));
        else if (message.compare(0, 4, "deck") == 0 && message.size() < kLongestDeck + 1000)
        {
            // If a deck choice and an invitation crossed in transit, both see the deck choice.
            if (mTrade && mTrade->withdrawForDuel())
                say(_("Your friend chose to duel"));
            if (mTrade && mTrade->trading()) continue;
            if (mWinston) mWinston->drop();
            if (mWinston && mWinston->active()) continue;
            keepFriendDeck(message.substr(4));
        }
        else if (message.compare(0, 3, "go ") == 0 && !mLink->isHost())
        {
            string drafted;
            if (mWinston && mWinston->friendDeck(drafted))
                keepFriendDeck(drafted);
            if (!ready())
                continue;
            unsigned int seed = 1;
            int first = 0;
            sscanf(message.c_str() + 3, "%u %i", &seed, &first);
            startDuel(seed, first ? 1 : 0);
            return;
        }

    if (mWinston)
    {
        string text;
        if (mWinston->friendDeck(text))
            keepFriendDeck(text);
        mWinston->update(dt);
        if (mWinston->takeNews(text))
            say(text);
    }

    //both decks are known on both sides: the one who asked draws who starts, and the duel begins
    if (mLink->state() == FriendLink::CONNECTED && mLink->isHost() && ready())
    {
        const unsigned int seed = ((unsigned int) rand() * 2654435761u) ^ (unsigned int) JGEGetTime();
        const int first = (seed >> 9) & 1;
        char message[64];
        sprintf(message, "go %u %i", seed ? seed : 1, first);
        mLink->send(message);
        mLink->update(JGEGetTime());
        startDuel(seed ? seed : 1, first);
        return;
    }

    while (JButton key = mEngine->ReadButton())
        pressed(key);
    finishTrade();
}

// Retire both offers and all shared pages. The receipt stays on screen, but
// a new invitation arriving before the player dismisses it is already safe.
void GameStateFriend::finishTrade()
{
    if (!mTrade || !mTrade->finished()) return;
    CardTrade * next = mTrade->nextTrade();
    SAFE_DELETE(mTrade);
    mTrade = next;
    mEngine->ResetInput();
}

void GameStateFriend::hint(JButton icon, const string& text)
{
    mHintX = SimpleMenu::RenderButtonHint(icon, text, mHintX, kHintY) + 6;
}

void GameStateFriend::renderSetUp()
{
    static const char * const steps[] = { "Open the menu of PPSSPP, then Settings, then Networking", "Tick \"Enable networking/WLAN\"",
                    "\"Ad hoc server address\": the same as your friend", "\"Nickname\": the name your friend will see" };
    renderSteps(_("Turn on the network in PPSSPP"), steps, 4, _("Then come back here: the rest goes by itself."));
}

void GameStateFriend::renderLooking()
{
    const FriendTransport::State air = mLink->transportState();
    const vector<FriendLink::Friend>& friends = mLink->friends();
    if (air != FriendTransport::READY)
    {
        const bool late = air == FriendTransport::UNREACHABLE;
        write(late ? _("The server does not answer") : _("Connecting"), kCenter, kPanelY + 64, 1.2f, gold(), JGETEXT_CENTER);
        renderDots(kCenter, kPanelY + 100, mTime);
        if (late)
            write(_("Check the Wi-Fi, or choose another ad hoc server in PPSSPP"), kCenter, kPanelY + 120, 0.95f, white(220), JGETEXT_CENTER,
                            kPanelWidth - 24);
        return;
    }
    if (friends.empty())
    {
        write(_("Looking for friends"), kCenter, kPanelY + 52, 1.2f, gold(), JGETEXT_CENTER);
        renderDots(kCenter, kPanelY + 88, mTime);
        write(_("Your friend has to open \"Play a friend\" too"), kCenter, kPanelY + 112, 1, white(230), JGETEXT_CENTER, kPanelWidth - 24);
        write(_("and use the same ad hoc server address in PPSSPP."), kCenter, kPanelY + 130, 1, white(230), JGETEXT_CENTER, kPanelWidth - 24);
        return;
    }

    write(_("Who do you want to play with?"), kPanelX + 16, kPanelY + 12, 1.1f, gold(), JGETEXT_LEFT, kPanelWidth - 32);
    size_t chosen = 0;
    for (size_t i = 0; i < friends.size(); ++i)
        if (friends[i].address == mChosen)
            chosen = i;
    const size_t first = chosen < (size_t) kMaxRows ? 0 : chosen - kMaxRows + 1;
    for (size_t i = first; i < friends.size() && i < first + kMaxRows; ++i)
    {
        const float y = kPanelY + 42 + (i - first) * kRowHeight;
        const bool ready = mLink->isCompatible(friends[i]) && !friends[i].busy;
        if (i == chosen)
            SimpleMenu::RenderHighlight(kPanelX + 10, y, kPanelWidth - 20, kRowHeight - 2);
        JRenderer::GetInstance()->FillCircle(kPanelX + 24, y + 11, 4, ready ? SCREEN_COLOR(255, 140, 206, 120) : SCREEN_COLOR(255, 120, 116, 110));
        write(friends[i].name, kPanelX + 38, y + 4, 1.05f, ready ? white() : grey(), JGETEXT_LEFT, 170);
        const bool other = !mLink->isCompatible(friends[i]);
        write(other ? _("other version of the game") : friends[i].busy ? _("is playing") : _("ready"),
            kPanelX + kPanelWidth - 20, y + 5, 0.9f, other && i == chosen ? gold() : grey(), JGETEXT_RIGHT, 130);
    }
}

void GameStateFriend::renderQuestion()
{
    const bool asking = mLink->state() == FriendLink::ASKING;
    write(mLink->friendName(), kCenter, kPanelY + 56, 1.5f, gold(), JGETEXT_CENTER, kPanelWidth - 40);
    write(asking ? _("Waiting for the answer") : _("wants to play with you"), kCenter, kPanelY + 88, 1.1f, white(230), JGETEXT_CENTER, kPanelWidth
                    - 24);
    if (asking)
        renderDots(kCenter, kPanelY + 122, mTime);
}

void GameStateFriend::renderConnected()
{
    const bool broken = mLink->isBroken();
    write(with(broken ? _("Waiting for %s to come back") : _("Connected to %s"), mLink->friendName()), kPanelX + 16, kPanelY + 12, 1.1f, gold(),
                    JGETEXT_LEFT, kPanelWidth - 110);
    renderBars(kPanelX + kPanelWidth - 40, kPanelY + 25, mLink->ping(), broken);
    if (mLink->ping() >= 0 && !broken)
    {
        char buffer[32];
        snprintf(buffer, sizeof(buffer), "%i ms", mLink->ping());
        write(buffer, kPanelX + kPanelWidth - 46, kPanelY + 14, 0.85f, grey(), JGETEXT_RIGHT);
    }
    JRenderer::GetInstance()->FillRect(kPanelX + 14, kPanelY + 34, kPanelWidth - 28, 1, SCREEN_COLOR(120, 242, 208, 122));

    if (mTrade && mTrade->invited() && !mDeckSent)
    {
        write(with(_("%s wants to trade"),mLink->friendName()), kCenter, 115, 1.2f, gold(), JGETEXT_CENTER,320);
        write(_("Only cards you offer or share are visible."), kCenter, 152, 1, white(), JGETEXT_CENTER);
        return;
    }
    if (mDecks.empty())
    {
        write(_("You have no deck yet. Make one in the deck editor first."), kCenter, kPanelY + 84, 1, white(230), JGETEXT_CENTER, kPanelWidth - 24);
        return;
    }
    if (mDeckSent)
    {
        write(mDecks[mDeckAt]->getName(), kCenter, kPanelY + 66, 1.3f, gold(), JGETEXT_CENTER, kPanelWidth - 40);
        write(with(_("Waiting for %s to choose a deck"), mLink->friendName()), kCenter, kPanelY + 100, 1, white(230), JGETEXT_CENTER, kPanelWidth - 24);
        renderDots(kCenter, kPanelY + 132, mTime);
        return;
    }
    write(mFriendDeckHere ? with(_("%s is ready. Choose your deck"), mLink->friendName()) : _("Choose your deck"), kPanelX + 16, kPanelY + 42, 1, white(230),
        JGETEXT_LEFT, kPanelWidth - 32);
    const size_t first = mDeckAt < (size_t) kDeckRows ? 0 : mDeckAt - kDeckRows + 1;
    for (size_t i = first; i < mDecks.size() && i < first + kDeckRows; ++i)
    {
        const float y = kPanelY + 64 + (i - first) * kRowHeight;
        if (i == mDeckAt)
            SimpleMenu::RenderHighlight(kPanelX + 10, y, kPanelWidth - 20, kRowHeight - 2);
        write(mDecks[i]->getName(), kPanelX + 24, y + 4, 1.05f, i == mDeckAt ? white() : grey(), JGETEXT_LEFT, kPanelWidth - 48);
    }
}

void GameStateFriend::Render()
{
    if (mLink && mLink->state() == FriendLink::CONNECTED && mDecksListed && mTrade && mTrade->active())
    {
        mTrade->render();
        return;
    }
    if (mLink && mLink->state() == FriendLink::CONNECTED && mWinston && mWinston->active())
    {
        mWinston->render();
        return;
    }
    renderFrame(_("Play a friend"), mLink ? with(_("You are %s"), mLink->name()) : "");
    if (!mLink)
        return;
    JRenderer * r = JRenderer::GetInstance();

    mHintX = kPanelX;
    const FriendLink::State state = mLink->state();
    const bool off = mLink->transportState() == FriendTransport::NO_WIRELESS;
    if (state == FriendLink::CONNECTED)
    {
        renderConnected();
        if (!mDeckSent && mDecks.size() && !(mTrade && mTrade->invited()))
            hint(JGE_BTN_OK, _("Play with this deck"));
        if (!mDeckSent && !mFriendDeckHere && mTrade && mTrade->available())
            hint(JGE_BTN_PRI, mTrade->invited() ? _("Join trade") : _("Trade"));
        if (!mDeckSent && !mFriendDeckHere && mWinston && mWinston->available() && !(mTrade && mTrade->invited()))
            hint(JGE_BTN_CANCEL, _("Draft"));
        hint(JGE_BTN_SEC, mTrade && mTrade->invited() && mTrade->supportsSeries() ? _("Decline") : _("Leave"));
    }
    else if (off)
    {
        renderSetUp();
        hint(JGE_BTN_SEC, _("Back"));
    }
    else if (state == FriendLink::LOOKING)
    {
        renderLooking();
        if (mLink->friends().size() && mLink->transportState() == FriendTransport::READY)
        {
            hint(JGE_BTN_OK, _("Ask to play"));
        }
        hint(JGE_BTN_SEC, _("Back"));
    }
    else
    {
        renderQuestion();
        if (state == FriendLink::ASKED)
            hint(JGE_BTN_OK, _("Play"));
        hint(JGE_BTN_SEC, state == FriendLink::ASKED ? _("Not now") : _("Cancel"));
    }

    mTip.render(120, 96, 240);
    if (mBannerTime > 0)
    {
        const int alpha = (int) (255 * std::min(1.0f, std::min(mBannerTime / 0.4f, (3.5f - mBannerTime) / 0.15f)));
        r->FillRect(kPanelX, kPanelY + kPanelHeight - 34, kPanelWidth, 34, SCREEN_COLOR(alpha * 235 / 255, 52, 40, 20));
        write(mBanner, kCenter, kPanelY + kPanelHeight - 25, 1, gold(alpha), JGETEXT_CENTER, kPanelWidth - 24);
    }
}
