#ifndef _FRIENDLINK_H_
#define _FRIENDLINK_H_

#include <map>
#include <string>
#include <vector>

/** Who is who on the air: the hardware address of a PSP */
struct FriendAddress
{
    unsigned char bytes[6];
    FriendAddress();
    bool operator==(const FriendAddress& other) const;
    bool operator<(const FriendAddress& other) const;
    static FriendAddress everybody();
};

/** What carries the packets. They can get lost, arrive twice or in another order: FriendLink deals with that. */
class FriendTransport
{
public:
    enum State
    {
        OFF,
        NO_WIRELESS, //switched off on the PSP, or in the settings of the emulator
        STARTING,
        UNREACHABLE, //still trying, but it takes too long
        READY
    };
    virtual ~FriendTransport() {}
    virtual State state() = 0;
    virtual void send(const FriendAddress& to, const char * data, int size) = 0;
    virtual int receive(FriendAddress& from, char * data, int max) = 0; //0: nothing (more) arrived

    static bool isAvailable();
    static FriendTransport * create(); //starts on its own; the caller deletes it
    static std::string nickname();
};

/**
 * Finds friends who have the same screen open, agrees with one of them to play, and then carries messages both ways:
 * all of them, once, in order, however bad the connection is. When it breaks, it goes on where it stopped.
 */
class FriendLink
{
public:
    enum State
    {
        LOOKING,
        ASKING, //waits for the answer of a friend
        ASKED, //a friend waits for our answer
        CONNECTED
    };
    enum News { NEWS_NONE, NEWS_DECLINED, NEWS_NO_ANSWER, NEWS_LEFT };
    struct Friend
    {
        FriendAddress address;
        std::string name;
        unsigned int build;
        bool busy;
        unsigned int lastSeen;
    };

    //build: both need the same game and the same cards. The transport is deleted with the link.
    FriendLink(FriendTransport * transport, const std::string& name, unsigned int build, unsigned int seed);
    ~FriendLink();

    void update(unsigned int now); //in milliseconds, at each frame

    State state() const { return mState; }
    FriendTransport::State transportState() const { return mTransport->state(); }
    const std::vector<Friend>& friends() const { return mFriends; }
    bool isCompatible(const Friend& f) const { return f.build == mBuild; }
    News takeNews(); //what ended the last conversation, once

    void ask(const FriendAddress& address);
    void accept();
    void decline();
    void leave(); //takes back the question, or ends the connection

    const std::string& name() const { return mName; }
    const std::string& friendName() const { return mFriendName; }
    unsigned int session() const { return mSession; }
    bool isHost() const { return mIsHost; } //the one who asked
    void send(const std::string& message);
    bool receive(std::string& message);

    int ping() const { return mPing; } //there and back, in milliseconds; -1: not known yet
    unsigned int silence() const { return mNow - mLastHeard; } //how long nothing was heard from the friend
    bool isBroken() const { return mState == CONNECTED && silence() > 2500; }
    unsigned int unsentBytes() const;

private:
    struct Chunk
    {
        std::string data;
        unsigned int sentAt;
        bool sent;
    };

    void startSession(const FriendAddress& address, const std::string& name, unsigned int session, State state);
    void connected();
    void end(News news);
    void sendHello();
    void sendSimple(char type, const FriendAddress& to, unsigned int session);
    void sendData(unsigned int sequence, const std::string& data);
    void handle(const FriendAddress& from, const char * data, int size);
    void handleData(const char * data, int size);
    void meet(const FriendAddress& from, const std::string& name, unsigned int build, bool busy);
    void pump();

    FriendTransport * mTransport;
    std::string mName;
    unsigned int mBuild, mSeed;
    unsigned int mNow;
    State mState;
    News mNews;
    std::vector<Friend> mFriends;

    FriendAddress mFriend;
    std::string mFriendName;
    unsigned int mSession, mDeclined;
    bool mIsHost, mGoodbye; //the friend said goodbye
    unsigned int mGoodbyeAt, mStartedAt, mLastHeard, mLastSent, mLastHello, mLastAsk;

    std::map<unsigned int, Chunk> mOut; //not confirmed yet, by number
    unsigned int mNextOut;
    std::map<unsigned int, std::string> mEarly; //arrived before one that is still missing
    unsigned int mNextIn;
    std::string mStream; //arrived in order, not read yet
    bool mMustConfirm;
    unsigned int mTheirClock, mTheirClockAt;
    bool mHasTheirClock;
    int mPing;
};

#endif
