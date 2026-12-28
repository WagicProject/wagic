#include "PrecompiledHeader.h"

#include "OnlineDuel.h"
#include "ActionLayer.h"
#include "ActionStack.h"
#include "DuelLayers.h"
#include "FriendLink.h"
#include "GameObserver.h"
#include "GameOptions.h"
#include "MTGGameZones.h"
#include "PanelLook.h"
#include "Player.h"
#include "TargetChooser.h"
#include "Winston.h"

namespace
{
    const float kLongestWait = 4.0f; //seconds a move waits for this copy of the duel to be where the friend's was
    const int kQuietFrames = 30; //nothing has changed here for that long: waiting longer will not help
    const size_t kMaxNotes = 300; //the last moves, and what followed the first difference
    const size_t kNotesAfterDifference = 80;

    inline void mix(unsigned int& sum, unsigned int value)
    {
        sum = (sum ^ value) * 16777619u;
    }

    void mixZone(unsigned int& sum, MTGGameZone * zone, bool order)
    {
        mix(sum, (unsigned int) zone->cards.size());
        unsigned int cards = 0;
        for (size_t i = 0; i < zone->cards.size(); ++i)
        {
            unsigned int id = (unsigned int) zone->cards[i]->getId();
            cards += order ? id * (unsigned int) (i + 1) : id;
            if (zone->cards[i]->isTapped())
                cards += 7919u * (order ? (unsigned int) (i + 1) : 1u);
            if (order)
                continue;
            //what ends or comes back at the turn of a phase takes a few frames: a move waits for that too
            MTGCardInstance * card = zone->cards[i];
            cards += (unsigned int) card->power * 1299709u + (unsigned int) card->toughness * 15485863u + (card->isPhased ? 104729u : 0);
            for (size_t c = 0; card->counters && c < card->counters->counters.size(); ++c)
                cards += (unsigned int) card->counters->counters[c]->nb * 32452843u;
        }
        mix(sum, cards);
    }
}

OnlineDuel * OnlineDuel::sInstance = NULL;

OnlineDuel * OnlineDuel::create(FriendLink * link)
{
    destroy();
    sInstance = NEW OnlineDuel(link);
    return sInstance;
}

void OnlineDuel::destroy()
{
    SAFE_DELETE(sInstance);
}

OnlineDuel::OnlineDuel(FriendLink * link) :
    seed(1), first(0), series(false), draft(false), mLink(link), mChoice(UNDECIDED), mPeerChoice(UNDECIDED), mConceded(false), mAnswer(-1), mRound(1),
    mSide(link->isHost() ? 0 : 1), mFrameSum(0), mSentThisFrame(0), mSentLastFrame(0), mFramesSinceMove(0),
    mFriendLeft(false), mCutShort(false), mGaveUp(false), mOutOfSync(false), mPlayedThisFrame(false), mOptionsSaved(false), mMovesOut(0), mMovesIn(0), mQuietFrames(0),
    mDifferences(0), mNotesSinceDifference(0)
{
    memset(interruptOn, 0, sizeof(interruptOn));
    wins[0] = wins[1] = 0;
    mSavedOptions[0] = mSavedOptions[1] = 0;
}

OnlineDuel::~OnlineDuel()
{
    if (mOptionsSaved)
    {
        options[Options::OPTIMIZE_HAND].number = mSavedOptions[0];
        options[Options::KICKERPAYMENT].number = mSavedOptions[1];
    }
    if (mLink && mLink->state() == FriendLink::CONNECTED)
    {
        flush(); //the move that ended the duel, when the player leaves at once
        mLink->leave();
    }
    saveNotes();
    SAFE_DELETE(mLink);
}

std::string OnlineDuel::friendName() const
{
    return mLink->friendName();
}

bool OnlineDuel::isBroken() const
{
    return mLink->isBroken();
}

void OnlineDuel::note(const std::string& line)
{
    if (mDifferences && mNotesSinceDifference++ > kNotesAfterDifference)
        return; //what led to the first difference stays in the notes
    mNotes.push_back(line);
    if (mNotes.size() > kMaxNotes)
        mNotes.pop_front();
}


//What was played, for when the two copies of a duel end up disagreeing: in the folder of the player's decks
void OnlineDuel::saveNotes()
{
    std::ofstream file;
    if (mNotes.size() && JFileSystem::GetInstance()->openForWrite(file, options.profileFile("online_duel_log.txt")))
    {
        file << "side " << mSide << " seed " << seed << " first " << first << " moves out " << mMovesOut << " in " << mMovesIn << " differences " << mDifferences << "\n";
        for (size_t i = 0; i < mNotes.size(); ++i)
            file << mNotes[i] << "\n";
        file.close();
    }
}

//The settings that change how a click is played are the same on both machines for the time of the duel
void OnlineDuel::prepare(GameObserver * game)
{
    if (!mOptionsSaved)
    {
        mSavedOptions[0] = options[Options::OPTIMIZE_HAND].number;
        mSavedOptions[1] = options[Options::KICKERPAYMENT].number;
        mOptionsSaved = true;
    }
    options[Options::OPTIMIZE_HAND].number = 0;
    options[Options::KICKERPAYMENT].number = 0;

    game->mOnlineSide = mSide;
    game->mOnlineFirst = first ? 1 : 0;
    for (int player = 0; player < 2; ++player)
        for (int phase = 0; phase < NB_PHASES; ++phase)
            game->mOnlineInterruptOn[player][phase] = interruptOn[player][phase];
    game->getRandomGenerator()->setOwnSeed(seed);
}

//Everything the rules look at, in one number
unsigned int OnlineDuel::stateSum(GameObserver * game)
{
    if (!game || !game->isStarted() || game->players.size() < 2)
        return 0;
    unsigned int sum = 2166136261u;
    mix(sum, (unsigned int) game->turn);
    mix(sum, (unsigned int) game->getCurrentGamePhase());
    mix(sum, (unsigned int) game->combatStep);
    mix(sum, game->currentPlayer == game->players[1] ? 1 : 0);
    mix(sum, game->currentlyActing() == game->players[1] ? 1 : 0);
    mix(sum, !game->isInterrupting ? 0 : game->isInterrupting == game->players[1] ? 2 : 1);
    Player * asked = game->mLayers->stackLayer()->askIfWishesToInterrupt;
    mix(sum, !asked ? 0 : asked == game->players[1] ? 2 : 1);
    mix(sum, (unsigned int) game->mLayers->stackLayer()->count(0, NOT_RESOLVED, 0));
    mix(sum, game->mLayers->actionLayer()->menuObject ? 1 : 0);
    mix(sum, game->getCurrentTargetChooser() ? 1 : 0);
    for (int i = 0; i < 2; ++i)
    {
        Player * p = game->players[i];
        mix(sum, (unsigned int) p->life);
        mix(sum, (unsigned int) p->poisonCount);
        mix(sum, (unsigned int) p->getManaPool()->getConvertedCost());
        mixZone(sum, p->game->library, true);
        mixZone(sum, p->game->hand, true);
        mixZone(sum, p->game->graveyard, true);
        mixZone(sum, p->game->inPlay, false);
        mixZone(sum, p->game->exile, false);
        mixZone(sum, p->game->reveal, false);
    }
    mix(sum, game->mExtraPayment ? 1 : 0);
    return sum ? sum : 1;
}

void OnlineDuel::receive()
{
    mLink->update(JGEGetTime());
    if (mLink->takeNews() == FriendLink::NEWS_LEFT || (mLink->state() != FriendLink::CONNECTED && !mGaveUp))
        mFriendLeft = true;
    std::string message;
    // The decision is the last message of this round. Leave any following
    // input in the ordered stream for the next duel or the lobby.
    while (!mPeerChoice && mLink->receive(message)) //also what arrived just before the friend left
    {
        if (message.compare(0, 2, "a ") == 0)
        {
            size_t space = message.find(' ', 2);
            if (space == std::string::npos)
                continue;
            Move move;
            move.sum = (unsigned int) strtoul(message.c_str() + 2, NULL, 10);
            move.waited = 0;
            size_t at = space + 1;
            while (at <= message.size())
            {
                size_t end = message.find('\n', at);
                if (end == std::string::npos)
                    end = message.size();
                if (end > at)
                    move.actions.push_back(message.substr(at, end - at));
                at = end + 1;
            }
            if (move.actions.size())
                mMoves.push_back(move);
        }
        else if (series && message == "concede")
            mConceded = true;
        else if (series && mGaveUp && message.compare(0, 5, "over ") == 0)
            mAnswer = std::min((unsigned int) atoi(message.c_str() + 5), 2u);
        else if (series && message == "again")
            mPeerChoice = AGAIN;
        else if (series && message == "lobby")
            mPeerChoice = LOBBY;
        else if (message == "bye")
            mFriendLeft = true;
    }
}

void OnlineDuel::pump(GameObserver * game)
{
    flush();
    receive();
    settle(game);
}

//The friend gave up: tell them how the duel ended here
void OnlineDuel::settle(GameObserver * game)
{
    if (!mConceded || mGaveUp || mAnswer >= 0 || !game)
        return;
    mAnswer = 1 - mSide;
    if (game->didWin())
        mAnswer = game->isDraw ? 2 : game->didWin(game->players[0]) ? 1 : 0;
    char buffer[16];
    sprintf(buffer, "over %i", mAnswer);
    if (mLink->state() == FriendLink::CONNECTED)
        mLink->send(buffer);
}

//What the player did in the last frame goes out as one message: the friend's machine plays it in one go too
void OnlineDuel::flush()
{
    if (mOutgoing.empty())
        return;
    if (mLink->state() == FriendLink::CONNECTED)
        mLink->send(mOutgoing);
    mOutgoing.clear();
}

void OnlineDuel::update(GameObserver * game, float dt)
{
    flush();
    receive();
    settle(game);
    mSentLastFrame = mSentThisFrame; //the friend's duel goes on for a frame between two moves, so this one does too
    mSentThisFrame = 0;
    mPlayedThisFrame = false;
    ++mFramesSinceMove;
    if (!game->isStarted())
        return;
    const unsigned int before = mFrameSum;
    mFrameSum = stateSum(game);
    mQuietFrames = mFrameSum == before ? mQuietFrames + 1 : 0;

    if (isGivingUp())
        return;
    if (conceded() && !game->didWin())
    {
        mCutShort = mFriendLeft && !mConceded && mAnswer < 0;
        const int loser = mAnswer >= 0 ? mAnswer : mGaveUp && mConceded ? 2 : mSide;
        game->isDraw = loser == 2;
        game->setLoser(game->players[loser == 2 ? 0 : loser]);
        return;
    }
    if (mFriendLeft && mMoves.empty() && mQuietFrames >= kQuietFrames && !game->didWin()) //the last move may still be ending the duel here
    {
        mCutShort = true;
        game->setLoser(game->players[1 - mSide]);
        return;
    }
    if (mMoves.empty() || mFramesSinceMove < 1 || game->didWin())
        return;

    //A move of the friend is played when this duel is where the friend's was. It gets there by itself:
    //what is left to happen here (something resolving, a phase starting) happened there before the move
    Move& move = mMoves.front();
    const bool same = move.sum == 0 || move.sum == mFrameSum;
    if (!same && move.waited < kLongestWait && mQuietFrames < kQuietFrames)
    {
        move.waited += dt;
        return;
    }
    char buffer[64];
    mOutOfSync = !same;
    if (!same)
        ++mDifferences;
    const std::vector<std::string> actions = move.actions;
    const unsigned int there = move.sum;
    mMoves.pop_front();
    mFramesSinceMove = 0;
    mPlayedThisFrame = true;
    for (size_t i = 0; i < actions.size(); ++i)
    {
        if (!same)
            sprintf(buffer, "DIFFERENT here %u there %u: ", mFrameSum, there);
        else
            sprintf(buffer, "in %u ", there);
        note(buffer + actions[i]);
        ++mMovesIn;
        game->applyRemoteAction(actions[i]);
    }
    game->afterMoves();
    if (!same)
        saveNotes();
}

void OnlineDuel::localAction(GameObserver *, const std::string& action)
{
    if (mLink->state() != FriendLink::CONNECTED)
        return;
    //the moves of one frame travel together, with the state the frame started in
    char buffer[32];
    if (mOutgoing.empty())
    {
        sprintf(buffer, "a %u ", mFrameSum);
        mOutgoing = buffer + action;
    }
    else
        mOutgoing += "\n" + action;
    sprintf(buffer, "out %u ", mFrameSum);
    note(buffer + action);
    ++mSentThisFrame;
    ++mMovesOut;
}

void OnlineDuel::giveUp()
{
    if (mGaveUp || mAnswer >= 0)
        return;
    mGaveUp = true;
    flush();
    if (mLink->state() == FriendLink::CONNECTED)
        mLink->send(series ? "concede" : "bye");
}

namespace
{
    FriendLink * returningLink = NULL;
}

void OnlineDuel::returnToLobby()
{
    returningLink = mLink;
    mLink = NULL;
}

FriendLink * OnlineDuel::resumeLobby()
{
    FriendLink * link = returningLink;
    returningLink = NULL;
    return link;
}

OnlineDuel::Choice OnlineDuel::choose(int key)
{
    if (key == JGE_BTN_SEC || ((!series || mFriendLeft) && key == JGE_BTN_OK))
        return EXIT;
    if (!series || mFriendLeft || isBroken()) return UNDECIDED;
    const bool decided = draft && (wins[0] >= Winston::WINS || wins[1] >= Winston::WINS);
    if (!mChoice && (key == JGE_BTN_OK || key == JGE_BTN_PRI))
    {
        mChoice = key == JGE_BTN_PRI || mPeerChoice == LOBBY || decided ? LOBBY : AGAIN;
        mLink->send(mChoice == AGAIN ? "again" : "lobby");
    }
    if (!mChoice || !mPeerChoice) return UNDECIDED;
    return mChoice == AGAIN && mPeerChoice == AGAIN ? AGAIN : LOBBY;
}

void OnlineDuel::nextRound()
{
    saveNotes();
    ++mRound;
    first = 1 - first;
    // Both machines advance the original shared seed exactly once.
    seed = 1664525u * seed + 1013904223u;
    if (!seed) seed = 1;
    mChoice = mPeerChoice = UNDECIDED;
    mAnswer = -1;
    mConceded = mGaveUp = mCutShort = mOutOfSync = mPlayedThisFrame = false;
    mSentThisFrame = mSentLastFrame = mFramesSinceMove = mMovesIn = mMovesOut = mQuietFrames = mDifferences = 0;
    mNotesSinceDifference = mFrameSum = 0;
    mMoves.clear();
    mNotes.clear();
    mOutgoing.clear();
}

void OnlineDuel::renderResult(bool won, bool bothDied)
{
    using namespace PanelLook;
    char round[32];
    snprintf(round, sizeof(round), _("Duel %i").c_str(), draft && wins[0] + wins[1] ? wins[0] + wins[1] : mRound);
    renderFrame(round, friendName());
    const bool draw = mConceded && mGaveUp;
    write(draw || bothDied ? translateAs("Draw", "result") : won ? _("You won") : with(_("%s won"), friendName()), kCenter, 63, 1.6f, gold(), JGETEXT_CENTER, 330);
    if (draft)
    {
        char score[64];
        snprintf(score, sizeof(score), _("Winston draft: %i to %i").c_str(), wins[0], wins[1]);
        write(score, kCenter, 129, 1.05f, gold(), JGETEXT_CENTER, 330);
    }
    string line = mFriendLeft ? with(_("%s left"), friendName()) : draw ? _("Both players gave up") :
        mGaveUp ? _("You gave up this duel") : mConceded ? with(_("%s gave up this duel"), friendName()) : _("Good game!");
    write(line, kCenter, 96, 1, white(), JGETEXT_CENTER, 330);
    JRenderer::GetInstance()->FillRect(83, 123, 314, 1, gold(95));
    if (mFriendLeft || !series)
        write(mFriendLeft ? draft && wins[0] < Winston::WINS && wins[1] < Winston::WINS ? _("The draft is saved. Connect again to go on.") : _("The session has ended") : _("Rematches need the new version on both devices"), kCenter, 162, 1, grey(), JGETEXT_CENTER, 330);
    else if (isBroken() || mChoice)
    {
        write(with(isBroken() ? _("Reconnecting to %s") : _("Waiting for %s to answer"), friendName()), kCenter, 148, 1.12f, gold(), JGETEXT_CENTER, 330);
        renderDots(kCenter, 193, JGEGetTime()/1000.0f);
    }
    else if (draft)
    {
        const bool decided = wins[0] >= Winston::WINS || wins[1] >= Winston::WINS;
        write(decided ? wins[0] > wins[1] ? _("You won the draft!") : with(_("%s won the draft"), friendName()) :
            mPeerChoice == AGAIN ? with(_("%s is ready for the next duel"), friendName()) :
            mPeerChoice == LOBBY ? with(_("%s changes the deck"), friendName()) :
            first == mSide ? with(_("%s goes first next time"), friendName()) : _("You go first next time"),
            kCenter, 151, decided ? 1.3f : 1, decided ? gold() : grey(), JGETEXT_CENTER, 330);
        if (decided || mPeerChoice == LOBBY)
            SimpleMenu::RenderButtonHint(JGE_BTN_OK, decided ? _("Continue") : _("Change the deck"), 99, 192);
        else
        {
            SimpleMenu::RenderButtonHint(JGE_BTN_OK, _("Next duel"), 99, 183);
            SimpleMenu::RenderButtonHint(JGE_BTN_PRI, _("Change the deck"), 99, 210);
        }
    }
    else
    {
        write(mPeerChoice == AGAIN ? with(_("%s wants a rematch"), friendName()) :
            mPeerChoice == LOBBY ? with(_("%s wants to change decks or trade"), friendName()) :
            first == mSide ? with(_("%s goes first next time"), friendName()) : _("You go first next time"),
            kCenter, 136, 1, gold(), JGETEXT_CENTER, 330);
        if (mPeerChoice != LOBBY)
            SimpleMenu::RenderButtonHint(JGE_BTN_OK, mPeerChoice ? _("Accept rematch") : _("Rematch with these decks"), 99, 178);
        SimpleMenu::RenderButtonHint(mPeerChoice == LOBBY ? JGE_BTN_OK : JGE_BTN_PRI,
            _("Choose decks or trade"), 99, mPeerChoice == LOBBY ? 185 : 210);
    }
    SimpleMenu::RenderButtonHint(JGE_BTN_SEC, _("Leave"), kPanelX, kHintY);
}

void OnlineDuel::renderStatus(GameObserver * game)
{
    using namespace PanelLook;
    JRenderer * r = JRenderer::GetInstance();
    if (mLink->state() == FriendLink::CONNECTED && mLink->isBroken())
    {
        r->FillRect(90, 118, 300, 34, SCREEN_COLOR(225, 30, 24, 14));
        write(_("Connection lost. Waiting for ") + mLink->friendName(), kCenter, 128, 1, gold(), JGETEXT_CENTER, 280);
    }
    else if (mOutOfSync)
        write(_("The two games differ"), kCenter, 2, 0.8f, SCREEN_COLOR(255, 230, 104, 78), JGETEXT_CENTER);
    else if (game->isStarted() && !game->didWin())
    {
        Player * them = game->players[1 - mSide];
        Player * asked = game->mLayers->stackLayer()->askIfWishesToInterrupt;
        if (asked && asked != them) return;
        const char * reason = NULL;
        if (asked == them) reason = "Waiting for %s to respond or pass";
        else if (game->playerChoosingMulliganCards() == them) reason = "%s is choosing a hand";
        else if (game->currentlyActing() == them)
        {
            if (game->getCurrentTargetChooser()) reason = "%s is choosing targets";
            else if (game->isInterrupting) reason = "%s is responding";
            else if (game->getCurrentGamePhase() == MTG_PHASE_COMBATBLOCKERS) reason = "%s is choosing blockers";
            else reason = "Waiting for %s to play";
        }
        if (!reason) return;
        r->FillRoundRect(90, 21, 288, 10, 6, SCREEN_COLOR(226, 16, 15, 18));
        renderDots(114, 32, JGEGetTime()/1000.0f);
        write(with(_(reason), friendName()), 260, 25, 1, gold(), JGETEXT_CENTER, 244);
    }
}
