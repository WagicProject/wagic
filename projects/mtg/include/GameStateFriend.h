#ifndef _GAME_STATE_FRIEND_H_
#define _GAME_STATE_FRIEND_H_

#include <JGE.h>
#include "Tip.h"
#include "GameState.h"
#include "FriendLink.h"

class DeckMetaData;
class CardTrade;
class WinstonScreen;

/**
 * "Play a friend": shows who has the same screen open, anywhere, and connects to the one the player chooses.
 * Nothing has to be typed.
 */
class GameStateFriend: public GameState
{
public:
    GameStateFriend(GameApp* parent);
    virtual ~GameStateFriend();

    virtual void Start();
    virtual void End();
    virtual void Update(float dt);
    virtual void Render();

private:
    Tip mTip; //the first time a new player is here
    enum { NB_GREETINGS = 4, NB_LINES = 5 };
    struct Line
    {
        bool mine;
        string text;
        float age;
    };

    void pressed(JButton key);
    void say(const string& message);
    void addLine(bool mine, const string& text);
    void renderLooking();
    void renderSetUp();
    void renderQuestion();
    void renderConnected();
    void hint(JButton icon, const string& text);
    void listDecks();
    void sendDeck();
    void finishTrade();
    void keepFriendDeck(const string& message);
    void startDuel(unsigned int seed, int first);
    bool ready() const; //both decks are known here

    FriendLink * mLink;
    CardTrade * mTrade;
    WinstonScreen * mWinston;
    FriendAddress mChosen; //the cursor stays on the friend, not on the line
    int mGreeting;
    vector<Line> mLines;
    string mBanner;
    float mBannerTime, mTime, mHintX;

    //the duel: each chooses a deck, the decks are exchanged, and the one who asked draws who starts
    vector<DeckMetaData*> mDecks;
    size_t mDeckAt;
    bool mDeckSent, mFriendDeckHere, mDecksListed;
    int mFriendInterruptOn[32];
};

#endif
