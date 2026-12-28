#ifndef _WINSTONSCREEN_H_
#define _WINSTONSCREEN_H_

#include "Draft.h"
#include "DraftView.h"
#include "FriendLink.h"
#include "Winston.h"

/**
 The Winston draft against a friend, inside "Play a friend": the question, the piles, the deck. The duels are ordinary
 online duels with the two decks (GameStateFriend starts them); after each the players come back here.

 It is saved after every move ("winston.txt"), and goes on when the same two are connected again. Until the first move it waits
 in "winston_next.txt": the friend may have made that move, and this one not heard of it.
 */
class WinstonScreen
{
public:
    enum { SIZE_OF_DECK_LIMIT = 2000 };

    WinstonScreen(FriendLink& connection);
    ~WinstonScreen();

    bool available() const { return mCapable; } //the friend's game knows it too
    bool active() const { return mState != LOBBY; }
    bool isReady() const { return mState == READY; }
    bool takeNews(std::string& text); //for the banner of the lobby

    void open(); //the list of sets, from the lobby
    void drop(); //the friend chose something else
    void receive(const std::string& message); //without the "wd "
    void press(JButton key);
    void update(float dt);
    void render();

    //For the duel
    static std::string deckFile() { return "winston_deck.txt"; }
    void duelStarts(int& mine, int& theirs); //both come back to this draft afterwards
    static bool record(bool won, int& mine, int& theirs); //the end of a duel. False: there is no such draft


    bool friendDeck(std::string& cards); //once, when it arrived

private:
    enum State { LOBBY, CHOOSING, ASKING, ASKED, STARTING, PICKING, CARDS, BUILDING, READY };
    enum { AGAIN = -1 }; //instead of the number of a set: the draft that was begun

    FriendLink& mLink;
    State mState;
    bool mCapable;
    unsigned int mTheirId; //the draft the friend has saved
    int mLine, mFirst, mAskedSet;
    bool mPays, mSynced, mIsNext;
    int mCredits;
    Winston mDraft;
    Draft mTools; //makes the packs, knows the lands
    DraftDeck mDeck;
    DraftView mView;
    std::string mNews, mTheirDeck;
    bool mHasTheirDeck;
    float mAge, mStill, mTime;
    int mCursor, mWait;
    std::vector<int> mShown; //the open cards: the pile, or what the player took last

    static unsigned int sSession; //of the connection a draft duel was started in

    void send(const std::string& text) { mLink.send("wd " + text); }
    static std::string file();
    static std::string nextFile();
    bool save();
    bool settle(); //cards that were taken go into the collection. False: they could not be saved
    void loadDeck();
    void meet(); //the draft the friend speaks of may be the one that waits for its first move
    void enter(State state);
    void lobby(const std::string& why);
    bool canContinue() const { return mDraft.id && mDraft.id == mTheirId && !mDraft.isDecided(); }
    bool canPay() const;
    void ask(bool pays);
    void accept(bool pays);
    void deal();
    bool begun(); //False: it could not be saved, and does not begin
    void pay();
    void goOn();
    void play(char what);
    void changed();
    void sendDeck();
    void fetchPictures();
    std::string payHint() const;
    void renderChoosing();
    void renderQuestion();
    void renderPiles();
    void renderReady();
    void renderBroken();
};

#endif
