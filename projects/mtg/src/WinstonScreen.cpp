#include "PrecompiledHeader.h"
#include "MenuSound.h"

#include "WinstonScreen.h"
#include "CardGui.h"
#include "GameApp.h"
#include "GameOptions.h"
#include "GameStateDraft.h"
#include "MenuSheet.h"
#include "MTGDeck.h"
#include "PlayerData.h"
#include "SavedFiles.h"

#include <ctime>

using namespace PanelLook;
using namespace DraftLook;

namespace
{
    const float kPileScale = 0.66f, kPileStep = 62;
    const float kLabelY = 98, kCardsY = 113;

    void drawBack(float x, float y, int alpha)
    {
        JQuadPtr back = WResourceManager::Instance()->GetQuad(kGenericCardThumbnailID);
        const float width = MTG_MINIIMAGE_WIDTH * kPileScale, height = MTG_MINIIMAGE_HEIGHT * kPileScale;
        if (!back.get())
        {
            JRenderer::GetInstance()->FillRect(x, y, width, height, SCREEN_COLOR(alpha, 74, 54, 36));
            return;
        }
        back->SetColor(ARGB(alpha, 255, 255, 255));
        const float hotX = back->mHotSpotX, hotY = back->mHotSpotY;
        back->SetHotSpot(0, 0);
        JRenderer::GetInstance()->RenderQuad(back.get(), x, y, 0, width / back->mWidth, height / back->mHeight);
        back->SetHotSpot(hotX, hotY);
        back->SetColor(ARGB(255, 255, 255, 255));
    }

    string cardCount(int count)
    {
        return numbers(count == 1 ? "%i card" : "%i cards", count);
    }
}

unsigned int WinstonScreen::sSession = 0;


WinstonScreen::WinstonScreen(FriendLink& connection) :
    mLink(connection), mState(LOBBY), mCapable(false), mTheirId(0), mLine(0), mFirst(0), mAskedSet(0), mPays(false), mSynced(false), mIsNext(false), mCredits(0),
    mHasTheirDeck(false), mAge(0), mStill(0), mTime(0), mCursor(0), mWait(0)
{
    string text;
    if (JFileSystem::GetInstance()->readIntoString(file(), text))
        mDraft.read(text);
    loadDeck();
    const bool back = sSession && sSession == mLink.session() && mDraft.id; //from a duel of this draft
    sSession = 0;
    if (mDraft.id && mDraft.isDecided())
    {
        if (settle())
            JFileSystem::GetInstance()->Remove(file());
        mDraft = Winston();
    }
    Winston next;
    if (JFileSystem::GetInstance()->readIntoString(nextFile(), text))
        next.read(text);
    std::ostringstream hello;
    hello << "v1 " << mDraft.id << " " << next.id; //the friend may have made the first move of that one
    send(hello.str());
    if (back && mDraft.id)
    {
        mTheirId = mDraft.id;
        mCapable = mSynced = true;
        goOn();
    }
}

WinstonScreen::~WinstonScreen()
{
    if (mState >= PICKING)
        settle();
}

string WinstonScreen::file()
{
    return options.profileFile("winston.txt");
}

string WinstonScreen::nextFile()
{
    return options.profileFile("winston_next.txt");
}

void WinstonScreen::loadDeck()
{
    mDeck = DraftDeck();
    mDeck.cards = mDraft.deck;
    for (int i = 0; i < 6; ++i)
        mDeck.lands[i] = mDraft.lands[i];
}

//An older draft stays until the first move of the new one
bool WinstonScreen::save()
{
    if (!mDraft.id)
        return true;
    mDraft.deck = mDeck.cards;
    mDraft.lands.assign(mDeck.lands, mDeck.lands + 6);
    if (mDraft.moves().empty())
    {
        mIsNext = true;
        return SavedFiles::write(nextFile(), mDraft.text());
    }
    if (!SavedFiles::write(file(), mDraft.text()))
        return false;
    if (mIsNext)
        JFileSystem::GetInstance()->Remove(nextFile());
    mIsNext = false;
    return true;
}

bool WinstonScreen::settle()
{
    if (!mDraft.id || !mDraft.mine)
        return true;
    const vector<int>& taken = mDraft.picks[mDraft.seat];
    if (mDraft.given >= (int) taken.size())
        return true;
    std::ostringstream name;
    name << "draft." << mDraft.id;
    if (!keep(taken, vector<int>(), name.str(), mDraft.given))
        return false;
    mDraft.given = (int) taken.size();
    save();
    return true;
}

void WinstonScreen::meet()
{
    string text;
    Winston next;
    if (mState != LOBBY || !mTheirId || mTheirId == mDraft.id || !JFileSystem::GetInstance()->readIntoString(nextFile(), text)
        || !next.read(text) || next.id != mTheirId || !settle())
        return;
    mDraft = next;
    mIsNext = true;
    loadDeck();
    std::ostringstream hello;
    hello << "v1 " << mDraft.id;
    send(hello.str());
}

bool WinstonScreen::takeNews(string& text)
{
    text = mNews;
    mNews = "";
    return text.size() > 0;
}

bool WinstonScreen::friendDeck(string& cards)
{
    if (mState != READY || !mHasTheirDeck)
        return false;
    cards = mTheirDeck;
    mHasTheirDeck = false;
    mTheirDeck = "";
    return true;
}

void WinstonScreen::enter(State state)
{
    mState = state;
    mAge = mStill = 0;
    if (state == CARDS)
        mView.open(&mDraft.picks[mDraft.seat], NULL, NULL);
    else if (state == BUILDING)
        mView.open(&mDraft.picks[mDraft.seat], &mDeck, &mTools.brain);
    else
        mView.close();
}

void WinstonScreen::lobby(const string& why)
{
    if (mState >= PICKING)
        settle();
    mSynced = mHasTheirDeck = false;
    mTheirDeck = mNews = "";
    if (why.size())
        mNews = with(why, mLink.friendName());
    enter(LOBBY);
    JGE::GetInstance()->ResetInput();
}

void WinstonScreen::drop()
{
    if (mState == CHOOSING || mState == ASKING || mState == ASKED)
        lobby(_("%s chose something else"));
}

/*---------------- the question -----------------*/

void WinstonScreen::open()
{
    if (!mCapable || mState != LOBBY)
        return;
    mCredits = PlayerData().credits;
    mLine = mFirst = 0;
    enter(CHOOSING);
}

bool WinstonScreen::canPay() const
{
    return mCredits >= GameStateDraft::price();
}

void WinstonScreen::ask(bool pays)
{
    const int line = mLine - (canContinue() ? 1 : 0);
    mAskedSet = line < 0 ? (int) AGAIN : line;
    mPays = pays;
    send(string("ask ") + (line < 0 ? "-" : Draft::kSets[line].id));
    enter(ASKING);
}

void WinstonScreen::accept(bool pays)
{
    mPays = pays;
    send("yes");
    if (mAskedSet == AGAIN)
        goOn();
    else
        enter(STARTING);
}

//The one who asked shuffles the packs, and sends the stack
void WinstonScreen::deal()
{
    const string set = Draft::kSets[mAskedSet].id;
    const unsigned int luck = (unsigned int) time(0) * 31u ^ ((unsigned int) rand() << 11) ^ (unsigned int) JGEGetTime();
    const vector<int> cards = mTools.makeStack(set, luck, Winston::PACKS);
    const unsigned int id = luck | 1;
    const int first = rand() & 1;
    const bool settled = settle(); //of an older draft
    if (!settled || !mDraft.begin(id, set, cards, first, 0))
    {
        send("no");
        lobby(settled ? _("These packs could not be made") : _("Could not save. Check free space."));
        return;
    }
    if (!begun()) //before the friend has the cards, and may move
    {
        send("no");
        return;
    }
    std::ostringstream message;
    message << "deal " << id << " " << set << " " << first;
    for (size_t i = 0; i < cards.size(); ++i)
        message << " " << cards[i];
    send(message.str());
}

bool WinstonScreen::begun()
{
    mDraft.friendName = mLink.friendName();
    mDraft.pays = mPays;
    mDeck = DraftDeck();
    mTheirId = 0; //from the first move on it can be continued
    if (!save())
    {
        mDraft = Winston();
        lobby(_("Could not save. Check free space."));
        return false;
    }
    mSynced = mDraft.seat == 1; //the one who dealt waits until the cards are there
    if (mSynced)
        send("sync 0 0 -");
    mTools.set = mDraft.set;
    changed();
    enter(PICKING);
    return true;
}

//With the first move, not before: a draft that never got going costs nothing
void WinstonScreen::pay()
{
    if (!mDraft.pays || mDraft.moves().empty())
        return;
    const int cost = GameStateDraft::price();
    PlayerData data;
    mDraft.pays = false;
    mDraft.mine = data.credits >= cost;
    if (!save()) //first: a crash must not take the money twice
    {
        mDraft.pays = true; //with the next move
        mDraft.mine = false;
        return;
    }
    if (!mDraft.mine)
        return;
    if (cost)
    {
        data.credits -= cost;
        data.save();
        sound("coin_pay.wav");
    }
    GameApp::mycredits = data.credits;
    options["drafts"].number = options["drafts"].number + 1;
    options.save();
}

//Where the draft stands. What one of the two has not seen yet comes with "sync"
void WinstonScreen::goOn()
{
    loadDeck();
    mTools.set = mDraft.set;
    std::ostringstream message;
    message << "sync " << mDraft.wins[0] << " " << mDraft.wins[1] << " " << (mDraft.moves().size() ? mDraft.moves() : "-");
    send(message.str());
    changed();
    enter(mDraft.isOver() ? BUILDING : PICKING);
}

/*---------------- what the friend says -----------------*/

void WinstonScreen::receive(const string& message)
{
    std::istringstream in(message);
    string word;
    in >> word;
    if (word == "v1")
    {
        mCapable = true;
        unsigned int next = 0;
        in >> mTheirId >> next;
        if (next && next == mDraft.id)
            mTheirId = next;
        meet();
    }
    else if (word == "ask")
    {
        string set;
        in >> set;
        //both asked at the same moment: the question of the one who opened the connection counts
        if (mState > ASKED || (mState == ASKING && mLink.isHost()))
            return;
        int asked = set == "-" ? (int) AGAIN : -2;
        for (int i = 0; i < Draft::kSetCount; ++i)
            if (set == Draft::kSets[i].id)
                asked = i;
        if (asked == -2 || (asked == AGAIN && !canContinue()))
        {
            send("no");
            return;
        }
        mAskedSet = asked;
        mCredits = PlayerData().credits;
        enter(ASKED);
        sound("bonus.wav");
    }
    else if (word == "yes" && mState != ASKING)
        send("stop"); //the question was taken back, and the answer crossed it
    else if (word == "yes")
    {
        if (mAskedSet == AGAIN)
            goOn();
        else
            deal();
    }
    else if (word == "no" && (mState == ASKING || mState == ASKED || mState == STARTING))
        lobby(mState == ASKING ? _("%s does not want to draft now") : _("%s took the question back"));
    else if (word == "deal" && mState == STARTING)
    {
        unsigned int id = 0;
        string set;
        int first = 0, card = 0;
        in >> id >> set >> first;
        vector<int> cards;
        while (cards.size() < 200 && (in >> card))
        {
            if (!MTGCollection()->getCardById(card))
                break;
            cards.push_back(card);
        }
        if (!settle())
        {
            send("stop");
            lobby(_("Could not save. Check free space."));
            return;
        }
        if (cards.size() != Winston::PACKS * Draft::PACK || setlist[set] < 0 || !mDraft.begin(id, set, cards, first, 1))
        {
            mDraft = Winston();
            send("stop");
            lobby(_("The two games do not have the same cards"));
            return;
        }
        if (!begun())
            send("stop");
    }
    else if (word == "sync" && mState >= PICKING)
    {
        int wins[2] = { 0, 0 };
        string moves;
        in >> wins[0] >> wins[1] >> moves;
        if (moves == "-") moves = "";
        if (!mDraft.follow(moves))
        {
            send("stop");
            lobby(_("The two drafts do not go together"));
            return;
        }
        for (int i = 0; i < 2; ++i)
            mDraft.wins[i] = std::max(mDraft.wins[i], std::min(wins[i], (int) Winston::WINS));
        mSynced = true;
        pay();
        save();
        changed();
        if (mDraft.isOver() && mState < BUILDING)
            enter(BUILDING);
    }
    else if (word == "m" && mState >= PICKING)
    {
        size_t number = 0;
        string what;
        in >> number >> what;
        if (number != mDraft.moves().size() || what.size() != 1 || mDraft.isMyTurn())
            return; //known already
        if (!mDraft.move(what[0]))
            return;
        pay();
        save();
        changed();
        if (mDraft.isOver())
            enter(BUILDING);
        else if (mDraft.isMyTurn())
            sound("card_flip.wav");
    }
    else if (word == "deck" && mState >= PICKING && message.size() > 5 && message.size() < SIZE_OF_DECK_LIMIT)
    {
        mTheirDeck = message.substr(5);
        mHasTheirDeck = true;
    }
    else if (word == "stop" && mState >= STARTING)
        lobby(mState == STARTING || mDraft.moves().empty() ? _("%s took the question back") : _("%s left the draft. It is saved"));
}

/*---------------- the player -----------------*/

void WinstonScreen::press(JButton key)
{
    const bool back = key == JGE_BTN_SEC;
    if (mState != CARDS && mState != BUILDING && (back || key == JGE_BTN_OK))
        MenuSound::play(back ? MenuSound::BACK : MenuSound::CHOOSE);
    const int lines = Draft::kSetCount + (canContinue() ? 1 : 0);
    switch (mState)
    {
    case CHOOSING:
    case ASKED:
    {
        const bool again = mState == ASKED ? mAskedSet == AGAIN : canContinue() && !mLine;
        if (back)
        {
            if (mState == ASKED) send("no");
            lobby("");
        }
        else if (mState == CHOOSING && (key == JGE_BTN_UP || key == JGE_BTN_DOWN))
        {
            mLine = (mLine + (key == JGE_BTN_DOWN ? 1 : lines - 1)) % lines;
            mFirst = std::max(std::min(mFirst, mLine), mLine - MenuSheet::kRows + 1);
            MenuSound::play(MenuSound::MOVE);
        }
        else if (!mLink.isBroken() && (key == JGE_BTN_OK || (key == JGE_BTN_PRI && !again && canPay() && GameStateDraft::price())))
        {
            const bool pays = !again && key == JGE_BTN_OK && canPay();
            if (mState == ASKED) accept(pays);
            else ask(pays);
        }
        return;
    }
    case ASKING:
        if (back)
        {
            send("no");
            lobby("");
        }
        return;
    case STARTING:
        if (back)
        {
            send("stop"); //the cards may be on their way already
            lobby("");
        }
        return;
    case PICKING:
        if (back)
        {
            send("stop");
            lobby("");
        }
        else if (key == JGE_BTN_CANCEL)
        {
            if (mDraft.picks[mDraft.seat].size())
                enter(CARDS);
        }
        else if (key == JGE_BTN_OK || key == JGE_BTN_PRI)
        {
            if (mAge > 0.35f) //a second press must not decide about cards that were not seen
                play(key == JGE_BTN_OK ? (char) Winston::TAKE : (char) Winston::LEAVE);
        }
        else if (mShown.size())
        {
            const int count = (int) mShown.size(), columns = std::max(5, (count + 1) / 2);
            int at = mCursor;
            if (key == JGE_BTN_LEFT) at = (at + count - 1) % count;
            else if (key == JGE_BTN_RIGHT) at = (at + 1) % count;
            else if ((key == JGE_BTN_UP || key == JGE_BTN_DOWN) && count > columns)
                at = at < columns ? std::min(at + columns, count - 1) : at - columns;
            if (at != mCursor)
            {
                mCursor = at;
                mStill = 0;
                MenuSound::play(MenuSound::MOVE);
            }
        }
        return;
    case CARDS:
        if (mView.press(key) == DraftView::LEAVE)
            enter(PICKING);
        return;
    case BUILDING:
        switch (mView.press(key))
        {
        case DraftView::CHANGED:
            save();
            break;
        case DraftView::LEAVE:
            send("stop");
            lobby("");
            break;
        case DraftView::READY:
            if (mSynced && !mLink.isBroken())
                sendDeck();
            break;
        default:
            break;
        }
        return;
    case READY:
        if (back)
            mLink.leave(); //the duel may be starting there already: only this ends it for both
        return;
    default:
        return;
    }
}

void WinstonScreen::play(char what)
{
    if (!mSynced || mLink.isBroken() || !mDraft.isMyTurn())
        return;
    std::ostringstream message;
    message << "m " << mDraft.moves().size() << " " << what;
    if (!mDraft.move(what))
        return;
    send(message.str());
    pay();
    save();
    sound(what == Winston::TAKE ? "card_draw.wav" : "card_flip.wav");
    changed();
    if (mDraft.isOver())
        enter(BUILDING);
}

//The cards on screen after a move
void WinstonScreen::changed()
{
    if (mDraft.moves().size())
        mTheirId = mDraft.id;
    vector<int> shown;
    if (mDraft.isMyTurn())
        shown = mDraft.piles[mDraft.at];
    else if (mDraft.turn >= 0)
        shown = mDraft.last[mDraft.seat].cards;
    if (shown != mShown)
    {
        mShown = shown;
        mCursor = 0;
        mStill = 0;
    }
    mAge = 0;
    if (mDraft.isOver() && mDeck.cards.empty() && !mDeck.landCount())
    {
        settle();
        mDeck = mTools.brain.build(mDraft.picks[mDraft.seat]);
        save();
    }
}

//As a file here, and the same text to the friend: both machines need both decks
void WinstonScreen::sendDeck()
{
    std::ostringstream cards;
    cards << "#NAME:" << with(_("Deck of %s"), mLink.name()) << "\n";
    for (size_t i = 0; i < mDeck.cards.size(); ++i)
        cards << mDeck.cards[i] << "\n";
    for (int color = 1; color < 6; ++color)
        for (int i = 0; i < mDeck.lands[color]; ++i)
            cards << mTools.basicLand(color) << "\n";
    if (!SavedFiles::write(options.profileFile(deckFile()), cards.str()))
        return;
    save();
    std::ostringstream message;
    message << "deck";
    for (int phase = 0; phase < NB_MTG_PHASES; ++phase)
        message << " " << options[Options::optionInterrupt(phase)].number;
    send(message.str() + "\n" + cards.str());
    enter(READY);
}

void WinstonScreen::duelStarts(int& mine, int& theirs)
{
    mine = mDraft.wins[mDraft.seat];
    theirs = mDraft.wins[1 - mDraft.seat];
    sSession = mLink.session();
}

bool WinstonScreen::record(bool won, int& mine, int& theirs)
{
    string text;
    Winston draft;
    if (!JFileSystem::GetInstance()->readIntoString(file(), text) || !draft.read(text))
        return false;
    int& wins = draft.wins[won ? draft.seat : 1 - draft.seat];
    if (!draft.isDecided())
        ++wins;
    mine = draft.wins[draft.seat];
    theirs = draft.wins[1 - draft.seat];
    SavedFiles::write(file(), draft.text());
    return true;
}

void WinstonScreen::update(float dt)
{
    mTime += dt;
    mAge += dt;
    mStill += dt;
    mView.update(dt);
    fetchPictures();
}

//One picture every other frame, as in the other draft
void WinstonScreen::fetchPictures()
{
    if (mWait > 0)
    {
        --mWait;
        return;
    }
    mWait = 1;
    if (mState == CARDS || mState == BUILDING)
    {
        mView.load();
        return;
    }
    if (mState != PICKING)
        return;
    for (size_t i = 0; i < mShown.size(); ++i)
        if (fetch(mShown[i], true))
            return;
    if (mStill > 0.1f && mCursor < (int) mShown.size())
        fetch(mShown[mCursor], false);
}

/*---------------- the screens -----------------*/

string WinstonScreen::payHint() const
{
    char text[96];
    const int cost = GameStateDraft::price();
    if (!cost)
        return _("Your first draft is free");
    if (canPay())
        snprintf(text, sizeof(text), _("$%i to keep the cards").c_str(), cost);
    else
        snprintf(text, sizeof(text), _("Keeping the cards costs $%i").c_str(), cost);
    return text;
}

void WinstonScreen::renderChoosing()
{
    const bool again = canContinue();
    MenuSheet::title(_("Winston draft"), with(_("With %s"), mLink.friendName()));
    MenuSheet::panel();
    const int count = Draft::kSetCount + (again ? 1 : 0);
    for (int i = mFirst; i < count && i < mFirst + MenuSheet::kRows; ++i)
    {
        const float y = MenuSheet::rowY(i - mFirst);
        if (i == mLine)
            MenuSheet::highlight(y);
        const int set = i - (again ? 1 : 0);
        MenuSheet::row(set < 0 ? _("Continue your draft") : GameStateDraft::setName(Draft::kSets[set].id), y, i == mLine);
    }
    MenuSheet::scrollbar(mFirst, count);
    MenuSheet::infoPanel();
    const int set = mLine - (again ? 1 : 0);
    MenuSheet::Hints hints;
    if (set < 0)
    {
        MenuSheet::info(GameStateDraft::setName(mDraft.set), mDraft.isOver() ? numbers("Duels: %i to %i", mDraft.wins[mDraft.seat], mDraft.wins[1 - mDraft.seat])
            : numbers("%i cards are left", mDraft.stackSize()), _("It goes on exactly where you left it."));
        hints.add(JGE_BTN_OK, _("Continue"));
    }
    else
    {
        MenuSheet::info(GameStateDraft::setName(Draft::kSets[set].id), _(Draft::kSets[set].note),
            _("One stack of 90 cards and three hidden piles. Look at a pile: take all of it, or leave it, and it grows. Then you both build a deck of 40, and who wins two duels wins."));
        write(payHint(), MenuSheet::kInfoX + 12, MenuSheet::kTop + 156, 1.15f, gold(), JGETEXT_LEFT, MenuSheet::kInfoWidth - 24);
        if (GameStateDraft::price())
            write(canPay() ? _("Or play for free: the cards go back.") : _("You play for free: the cards go back."), MenuSheet::kInfoX + 12, MenuSheet::kTop + 174, 1, grey(), JGETEXT_LEFT,
                MenuSheet::kInfoWidth - 24);
        hints.add(JGE_BTN_OK, canPay() ? _("Ask, keep the cards") : _("Ask"));
        if (canPay() && GameStateDraft::price())
            hints.add(JGE_BTN_PRI, _("Ask, play for free"));
    }
    hints.back(_("Back"));
}

void WinstonScreen::renderQuestion()
{
    const bool again = mAskedSet == AGAIN;
    const string set = GameStateDraft::setName(again ? mDraft.set : string(Draft::kSets[mAskedSet].id));
    renderFrame(_("Winston draft"), with(_("With %s"), mLink.friendName()));
    write(set, kCenter, kPanelY + 18, 1.5f, gold(), JGETEXT_CENTER, kPanelWidth - 40);
    MenuSheet::Hints hints;
    if (mState != ASKED)
    {
        write(with(mState == ASKING ? _("Waiting for %s to answer") : _("%s shuffles the packs"), mLink.friendName()), kCenter, kPanelY + 74, 1.1f, white(230), JGETEXT_CENTER, kPanelWidth - 24);
        renderDots(kCenter, kPanelY + 112, mTime);
        hints.back(_("Cancel"));
        return;
    }
    write(with(again ? _("%s wants to continue your draft") : _("%s wants to draft with you"), mLink.friendName()), kCenter, kPanelY + 46, 1.1f, white(), JGETEXT_CENTER, kPanelWidth - 24);
    if (again)
        hints.add(JGE_BTN_OK, _("Continue"));
    else
    {
        writeLines(_("One stack of 90 cards and three hidden piles. Look at a pile: take all of it, or leave it, and it grows. Then you both build a deck of 40, and who wins two duels wins."),
            kPanelY + 76, 1, white(220), 4);
        write(payHint(), kCenter, kPanelY + 150, 1.1f, gold(), JGETEXT_CENTER, kPanelWidth - 24);
        if (GameStateDraft::price())
            write(canPay() ? _("Or play for free: the cards go back.") : _("You play for free: the cards go back."), kCenter, kPanelY + 169, 1, grey(), JGETEXT_CENTER, kPanelWidth - 24);
        hints.add(JGE_BTN_OK, canPay() ? _("Play, keep the cards") : _("Play"));
        if (canPay() && GameStateDraft::price())
            hints.add(JGE_BTN_PRI, _("Play for free"));
    }
    hints.back(_("Not now"));
}

void WinstonScreen::renderPiles()
{
    JRenderer * r = JRenderer::GetInstance();
    const bool mine = mDraft.isMyTurn();
    const string& name = mLink.friendName();
    MenuSheet::title(GameStateDraft::setName(mDraft.set), mine ? _("Your turn") : with(_("%s is choosing"), name));
    const float width = MTG_MINIIMAGE_WIDTH * kPileScale, height = MTG_MINIIMAGE_HEIGHT * kPileScale;
    for (int i = -1; i < Winston::PILES; ++i)
    {
        const int count = i < 0 ? mDraft.stackSize() : (int) mDraft.piles[i].size();
        const int backs = i < 0 ? std::min(5, (count + 17) / 18) : std::min(4, count);
        const float x = kGridX + (i + 1) * kPileStep, y = kGridY;
        const bool looked = i == mDraft.at;
        if (looked)
            r->FillRect(x - 3, y - 3, width + 6 + 2 * std::max(0, backs - 1), height + 6, mine ? gold() : grey(150));
        for (int c = 0; c < backs; ++c)
            drawBack(x + 2 * c, y, 255);
        if (!backs)
            r->FillRect(x, y, width, height, SCREEN_COLOR(90, 0, 0, 0));
        if (i >= 0)
            write(numbers("%i", i + 1), x + width + 9 + 2 * std::max(0, backs - 1) - (backs ? 2 : 0), y + 14, 1.3f, looked ? gold() : grey(), JGETEXT_CENTER);
        write(cardCount(count), x + width / 2 + 2, y + height + 2, 0.85f, looked ? white() : grey(), JGETEXT_CENTER, kPileStep - 6);
    }

    //what is open, and what the friend did last
    const Winston::Event& own = mDraft.last[mDraft.seat];
    const Winston::Event& other = mDraft.last[1 - mDraft.seat];
    string open, news;
    if (mine)
        open = numbers("Pile %i", mDraft.at + 1);
    else if (own.player >= 0)
        open = own.pile < 0 ? _("You drew") : _("You took");
    if (!mine)
        news = with(_("%s looks at pile "), name) + numbers("%i", mDraft.at + 1);
    else if (other.player >= 0)
        news = with(other.pile < 0 ? _("%s drew from the stack") : _("%s took pile "), name) + (other.pile < 0 ? "" : numbers("%i (", other.pile + 1) + cardCount((int) other.cards.size()) + ")");
    write(open, kGridX, kLabelY - 1, 1.05f, gold(), JGETEXT_LEFT, 80);
    write(news, kGridX + 244, kLabelY - 1, 0.95f, grey(), JGETEXT_RIGHT, 160);

    const int count = (int) mShown.size(), columns = std::max(5, (count + 1) / 2);
    const float step = columns > 5 ? (244.0f - MTG_MINIIMAGE_WIDTH) / (columns - 1) : kStepX;
    for (int pass = 0; pass < 2; ++pass)
        for (int i = 0; i < count; ++i)
        {
            if ((i == mCursor) != (pass == 1)) //the one under the cursor lies over the others
                continue;
            const float x = kGridX + (i % columns) * step, y = kCardsY + (i / columns) * kStepY, in = std::max(0.0f, std::min(1.0f, (mStill + mAge - 0.02f * i) * 6));
            if (pass)
                r->FillRect(x - 2.5f, y - 2.5f, MTG_MINIIMAGE_WIDTH + 5, MTG_MINIIMAGE_HEIGHT + 5, mine ? gold() : grey());
            renderThumb(mShown[i], x, y, 1, (int) (255 * in));
        }
    if (count)
        renderBig(mShown[std::min(mCursor, count - 1)]);
    else
    {
        renderDots(kGridX + 122, 160, mTime);
        write(with(_("%s begins"), name), kGridX + 122, 176, 1.1f, white(), JGETEXT_CENTER, 200);
    }
    renderCounts(mDraft.picks[mDraft.seat], -1);

    MenuSheet::Hints hints;
    if (mine && !mLink.isBroken() && mSynced)
    {
        hints.add(JGE_BTN_OK, count == 1 ? _("Take it") : numbers("Take all %i", count));
        if (mDraft.canLeave())
            hints.add(JGE_BTN_PRI, mDraft.at < Winston::PILES - 1 ? _("Next pile") : _("Draw from the stack"));
    }
    if (mDraft.picks[mDraft.seat].size())
        hints.add(JGE_BTN_CANCEL, _("My cards"));
    hints.back(_("Leave"));
}

void WinstonScreen::renderReady()
{
    renderFrame(_("Winston draft"), GameStateDraft::setName(mDraft.set));
    write(numbers("Duels: %i to %i", mDraft.wins[mDraft.seat], mDraft.wins[1 - mDraft.seat]), kCenter, kPanelY + 40, 1.4f, gold(), JGETEXT_CENTER);
    write(with(_("Waiting for %s to build a deck"), mLink.friendName()), kCenter, kPanelY + 84, 1.1f, white(230), JGETEXT_CENTER, kPanelWidth - 24);
    renderDots(kCenter, kPanelY + 122, mTime);
    MenuSheet::Hints().back(_("Leave"));
}

void WinstonScreen::renderBroken()
{
    JRenderer::GetInstance()->FillRect(90, 118, 300, 34, SCREEN_COLOR(235, 30, 24, 14));
    write(with(_("Waiting for %s to come back"), mLink.friendName()), kCenter, 128, 1, gold(), JGETEXT_CENTER, 280);
}

void WinstonScreen::render()
{
    if (mState != ASKED && mState != ASKING && mState != STARTING && mState != READY)
        MenuSheet::background(mState == CHOOSING ? 0 : 60);
    switch (mState)
    {
    case CHOOSING:
        renderChoosing();
        break;
    case ASKING:
    case ASKED:
    case STARTING:
        renderQuestion();
        break;
    case PICKING:
        renderPiles();
        break;
    case CARDS:
        mView.render(mDraft.isMyTurn() ? _("Your turn") : with(_("%s is choosing"), mLink.friendName()));
        break;
    case BUILDING:
        mView.render("");
        break;
    case READY:
        renderReady();
        break;
    default:
        return;
    }
    if (mLink.isBroken())
        renderBroken();
}
