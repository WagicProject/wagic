#ifndef _ONLINEDUEL_H_
#define _ONLINEDUEL_H_

#include <deque>
#include <string>
#include <vector>

class FriendLink;
class GameObserver;

/**
 A duel against a friend, each on their own machine.

 Both machines run the whole duel: the same decks, the same random numbers, the same rules. All that travels
 is what a player does (a card clicked, a phase passed, an answer given), in the words the game already uses
 to record a duel. A move of the friend is played here once this copy of the duel is exactly where the
 friend's copy was when the move was made: every move comes with a sum of the state it was made in.
 */
class OnlineDuel
{
public:
    enum { NB_PHASES = 32, kRestFrames = 2 };

    static OnlineDuel * instance() { return sInstance; }
    //Takes the link over: it lives as long as the duel
    static OnlineDuel * create(FriendLink * link);
    static void destroy();

    //Agreed on before the duel
    unsigned int seed;
    int first; //who starts: 0 the one who asked to play, 1 the one who accepted
    std::string deckFile[2], deckFileSmall[2];
    int interruptOn[2][NB_PHASES];

    int side() const { return mSide; } //the player who sits here
    std::string friendName() const;

    void prepare(GameObserver * game); //before the players are loaded
    void update(GameObserver * game, float dt); //at each frame, before the duel's own update
    void pump(GameObserver * game); //when the duel does not go on (a menu, the result): keeps the connection alive
    void localAction(GameObserver * game, const std::string& action);
    enum Choice { UNDECIDED, AGAIN, LOBBY, EXIT };
    //The friend's machine has the last word on how the duel ended: it may just have ended there in another way, or the friend
    //gave up too. The duel stands still here until it has answered, also when the connection is gone for a while
    void giveUp();
    bool isGivingUp() const { return mGaveUp && !mConceded && mAnswer < 0 && series && !mFriendLeft; }
    bool conceded() const { return mGaveUp || mConceded; }
    bool connected() const { return !mFriendLeft; }
    bool series;
    bool draft; //with the decks of a Winston draft: a match, and wins are counted
    int wins[2]; //of the draft: this player's, the friend's
    bool counts() const { return !mCutShort && !(mGaveUp && mConceded); } //not one that ended because the connection was gone, or that both gave up
    Choice choose(int key);
    void nextRound();
    void renderResult(bool won, bool bothDied);
    static FriendLink * resumeLobby();
    void returnToLobby();

    //The player (and what the game does for them: passing a phase, the time to answer running out) only moves when the
    //duel is at rest: nothing has changed for a few frames, and nothing was played in this one. A state at rest is one the
    //friend's machine reaches too, and stays in; a state in between may be gone there before the move arrives
    bool mayActNow() const { return !mPlayedThisFrame && !mSentThisFrame && !mSentLastFrame && mQuietFrames >= kRestFrames; }
    bool isOutOfSync() const { return mOutOfSync; }
    int differences() const { return mDifferences; }
    int movesIn() const { return mMovesIn; }
    int movesOut() const { return mMovesOut; }
    bool isBroken() const;
    void renderStatus(GameObserver * game);

    static unsigned int stateSum(GameObserver * game);

private:
    struct Move
    {
        unsigned int sum; //of the state the move was made in; 0: not known
        std::vector<std::string> actions; //made in one frame: played in one go
        float waited;
    };

    OnlineDuel(FriendLink * link);
    ~OnlineDuel();
    void receive();
    void settle(GameObserver * game);
    void note(const std::string& line);
    void saveNotes();
    void flush();

    static OnlineDuel * sInstance;

    FriendLink * mLink;
    Choice mChoice, mPeerChoice;
    bool mConceded;
    int mAnswer; //to who gave up, theirs or ours: who lost, 2 for a draw. -1: none yet
    int mRound;
    int mSide;
    std::deque<Move> mMoves; //of the friend, not played yet
    unsigned int mFrameSum; //the state at the start of this frame
    std::string mOutgoing; //the moves of this frame, sent together
    int mSentThisFrame, mSentLastFrame, mFramesSinceMove;
    bool mFriendLeft, mCutShort, mGaveUp, mOutOfSync, mPlayedThisFrame;
    std::string mFrameState; //lab only
    int mSavedOptions[2];
    bool mOptionsSaved;
    std::deque<std::string> mNotes;
    int mMovesOut, mMovesIn, mQuietFrames, mDifferences;
    size_t mNotesSinceDifference;
};

#endif
