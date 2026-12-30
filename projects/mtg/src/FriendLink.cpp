#include "PrecompiledHeader.h"

#include <string.h>

#include "FriendLink.h"

namespace
{
    const char kProtocol = 1;
    enum { TYPE_HELLO = 'H', TYPE_ASK = 'A', TYPE_NO = 'N', TYPE_BYE = 'B', TYPE_DATA = 'D' };
    const int kHeader = 8, kDataHeader = kHeader + 20;
    const int kMaxPacket = 1200;
    const unsigned int kChunk = 1000, kWindow = 32, kLastWords = 4;

    const unsigned int kHelloEvery = 700, kAskEvery = 400, kKeepAlive = 250;
    const unsigned int kForgetFriend = 4000, kNoAnswer = 60000;
    const unsigned int kListenOn = 300;
    const unsigned int kAskGone = 2500; //the one who asks repeats it: silence means the question was taken back

    void put(std::string& out, unsigned int value)
    {
        for (int i = 0; i < 4; ++i)
            out += (char) ((value >> (8 * i)) & 255);
    }

    unsigned int get(const char * in)
    {
        const unsigned char * b = (const unsigned char *) in;
        return b[0] | (b[1] << 8) | (b[2] << 16) | ((unsigned int) b[3] << 24);
    }

    std::string header(char type, unsigned int session)
    {
        std::string out = "Wg";
        out += kProtocol;
        out += type;
        put(out, session);
        return out;
    }

    //Most fonts draw only plain letters: a name without any would be an empty line in the lobby
    std::string readable(std::string name)
    {
        bool plain = false;
        for (size_t i = 0; i < name.size(); ++i)
        {
            if ((unsigned char) name[i] < 32)
                name[i] = ' ';
            plain = plain || (name[i] > 32 && name[i] < 127);
        }
        if (!plain)
            name = name.find_first_not_of(' ') == std::string::npos ? "Player" : "Player " + name;
        //cut before a letter of several bytes, not inside
        size_t end = name.size() < 24 ? name.size() : 24, letter = end;
        while (letter && (name[letter - 1] & 0xC0) == 0x80)
            --letter;
        const unsigned char first = letter ? name[letter - 1] : 0;
        if (first >= 0xC0 && end - letter + 1 < (first >= 0xF0 ? 4u : first >= 0xE0 ? 3u : 2u))
            end = letter - 1;
        return name.substr(0, end);
    }

    //a comes before b, also when the counter starts again from zero
    bool isBefore(unsigned int a, unsigned int b)
    {
        return (int) (a - b) < 0;
    }
}

FriendAddress::FriendAddress()
{
    memset(bytes, 0, sizeof(bytes));
}

bool FriendAddress::operator==(const FriendAddress& other) const
{
    return !memcmp(bytes, other.bytes, sizeof(bytes));
}

bool FriendAddress::operator<(const FriendAddress& other) const
{
    return memcmp(bytes, other.bytes, sizeof(bytes)) < 0;
}

FriendAddress FriendAddress::everybody()
{
    FriendAddress address;
    memset(address.bytes, 255, sizeof(address.bytes));
    return address;
}

FriendLink::FriendLink(FriendTransport * transport, const std::string& name, unsigned int build, unsigned int seed) :
    mTransport(transport), mName(readable(name)), mBuild(build), mSeed(seed), mNow(0), mState(LOOKING), mNews(NEWS_NONE), mSession(0),
    mDeclined(0), mIsHost(false), mGoodbye(false), mGoodbyeAt(0), mStartedAt(0), mLastHeard(0), mLastSent(0), mLastHello(0), mLastAsk(0), mNextOut(0), mNextIn(0),
    mMustConfirm(false), mTheirClock(0), mTheirClockAt(0), mHasTheirClock(false), mPing(-1)
{
}

FriendLink::~FriendLink()
{
    leave();
    delete mTransport;
}

FriendLink::News FriendLink::takeNews()
{
    News news = mNews;
    mNews = NEWS_NONE;
    return news;
}

void FriendLink::startSession(const FriendAddress& address, const std::string& name, unsigned int session, State state)
{
    mFriend = address;
    mFriendName = name;
    mSession = session;
    mState = state;
    mIsHost = state == ASKING;
    mStartedAt = mLastHeard = mNow;
    mLastAsk = mNow - kAskEvery;
    mNews = NEWS_NONE;
    mOut.clear();
    mEarly.clear();
    mStream.clear();
    mNextOut = mNextIn = 0;
    mMustConfirm = mHasTheirClock = mGoodbye = false;
    mPing = -1;
}

void FriendLink::connected()
{
    mState = CONNECTED;
    mLastHeard = mNow;
    mMustConfirm = true;
}

void FriendLink::end(News news)
{
    mState = LOOKING;
    mNews = news;
    mSession = 0;
    mOut.clear();
    mEarly.clear();
    if (news != NEWS_LEFT) //what the friend said before leaving can still be read
        mStream.clear();
    mLastHello = mNow - kHelloEvery;
}

void FriendLink::ask(const FriendAddress& address)
{
    if (mState != LOOKING)
        return;
    for (size_t i = 0; i < mFriends.size(); ++i)
        if (mFriends[i].address == address)
        {
            mSeed = mSeed * 1103515245u + 12345u + mNow;
            const unsigned int session = (mSeed >> 3) | 1; //never 0
            startSession(address, mFriends[i].name, session, ASKING);
            return;
        }
}

void FriendLink::accept()
{
    if (mState == ASKED)
        connected();
}

void FriendLink::decline()
{
    if (mState != ASKED)
        return;
    mDeclined = mSession;
    sendSimple(TYPE_NO, mFriend, mSession);
    end(NEWS_NONE);
}

void FriendLink::leave()
{
    if (mState == ASKED)
        decline();
    if (mState == LOOKING)
        return;
    if (mState == CONNECTED) //the last words, if they may not have arrived: there is no later
        for (int i = 0; i < 3; ++i)
        {
            unsigned int count = 0;
            for (std::map<unsigned int, Chunk>::iterator it = mOut.begin(); it != mOut.end() && count < kLastWords; ++it, ++count)
                sendData(it->first, it->second.data);
        }
    for (int i = 0; i < 3; ++i) //nobody confirms this one. If all get lost, the next packet of the friend is answered with it again
        sendSimple(TYPE_BYE, mFriend, mSession);
    end(NEWS_NONE);
}

void FriendLink::send(const std::string& message)
{
    if (mState != CONNECTED)
        return;
    std::string stream;
    put(stream, (unsigned int) message.size());
    stream += message;
    for (size_t at = 0; at < stream.size(); at += kChunk)
    {
        Chunk& chunk = mOut[mNextOut++];
        chunk.data = stream.substr(at, kChunk);
        chunk.sent = false;
        chunk.sentAt = 0;
    }
}

bool FriendLink::receive(std::string& message)
{
    if (mStream.size() < 4)
        return false;
    const unsigned int size = get(mStream.data());
    if (mStream.size() - 4 < size)
        return false;
    message = mStream.substr(4, size);
    mStream.erase(0, 4 + size);
    return true;
}

unsigned int FriendLink::unsentBytes() const
{
    unsigned int bytes = 0;
    for (std::map<unsigned int, Chunk>::const_iterator it = mOut.begin(); it != mOut.end(); ++it)
        bytes += (unsigned int) it->second.data.size();
    return bytes;
}

void FriendLink::sendHello()
{
    std::string out = header(TYPE_HELLO, 0);
    put(out, mBuild);
    out += (char) (mState == LOOKING ? 0 : 1);
    out += mName;
    mTransport->send(FriendAddress::everybody(), out.data(), (int) out.size());
    mLastHello = mNow;
}

void FriendLink::sendSimple(char type, const FriendAddress& to, unsigned int session)
{
    std::string out = header(type, session);
    put(out, mBuild);
    out += (char) 1;
    out += mName;
    mTransport->send(to, out.data(), (int) out.size());
}

void FriendLink::sendData(unsigned int sequence, const std::string& data)
{
    std::string out = header(TYPE_DATA, mSession);
    put(out, sequence);
    put(out, mNextIn);
    put(out, mNow);
    put(out, mTheirClock);
    put(out, mHasTheirClock ? mNow - mTheirClockAt : 0xFFFFFFFFu);
    out += data;
    mTransport->send(mFriend, out.data(), (int) out.size());
    mLastSent = mNow;
    mMustConfirm = false;
}

void FriendLink::meet(const FriendAddress& from, const std::string& name, unsigned int build, bool busy)
{
    size_t i = 0;
    while (i < mFriends.size() && !(mFriends[i].address == from))
        ++i;
    if (i == mFriends.size())
    {
        if (i >= 16)
            return;
        mFriends.push_back(Friend());
        mFriends[i].address = from;
    }
    mFriends[i].name = name;
    mFriends[i].build = build;
    mFriends[i].busy = busy;
    mFriends[i].lastSeen = mNow;
}

void FriendLink::handle(const FriendAddress& from, const char * data, int size)
{
    if (size < kHeader || data[0] != 'W' || data[1] != 'g' || data[2] != kProtocol)
        return;
    const char type = data[3];
    const unsigned int session = get(data + 4);

    if (type == TYPE_DATA)
    {
        if (session == mSession && from == mFriend && (mState == ASKING || mState == CONNECTED))
        {
            if (mState == ASKING) //that is the yes
                connected();
            handleData(data, size);
        }
        else if (session != mSession)
            sendSimple(TYPE_BYE, from, session); //a game that is over for us
        return;
    }

    if (size < kHeader + 5)
        return;
    const unsigned int build = get(data + kHeader);
    const bool busy = data[kHeader + 4] != 0;
    const std::string name = readable(std::string(data + kHeader + 5, size - kHeader - 5));

    switch (type)
    {
    case TYPE_HELLO:
        meet(from, name, build, busy);
        break;
    case TYPE_ASK:
        meet(from, name, build, true);
        if (session == mSession && from == mFriend)
        {
            mLastHeard = mNow;
            break;
        }
        if (session == mDeclined)
        {
            sendSimple(TYPE_NO, from, session);
            break;
        }
        if (build != mBuild || mState == CONNECTED)
            break;
        if (mState == ASKING && from == mFriend) //both asked each other at the same time: that is a yes. One of the two questions counts
        {
            if (session > mSession)
            {
                startSession(from, name, session, ASKED);
                connected();
            }
            break;
        }
        if (mState == LOOKING)
            startSession(from, name, session, ASKED);
        break;
    case TYPE_NO:
        if (mState == ASKING && session == mSession)
            end(NEWS_DECLINED);
        break;
    case TYPE_BYE:
        if (session == mSession && mState == CONNECTED)
        {
            if (!mGoodbye) //it may have overtaken the last words
                mGoodbyeAt = mNow;
            mGoodbye = true;
        }
        else if (session == mSession && mState != LOOKING)
            end(mState == ASKED ? NEWS_NONE : NEWS_LEFT);
        break;
    default:
        break;
    }
}

void FriendLink::handleData(const char * data, int size)
{
    if (size < kDataHeader)
        return;
    mLastHeard = mNow;
    const unsigned int sequence = get(data + kHeader), confirmed = get(data + kHeader + 4), clock = get(data + kHeader + 8), echo = get(
                    data + kHeader + 12), held = get(data + kHeader + 16);

    while (mOut.size() && isBefore(mOut.begin()->first, confirmed))
        mOut.erase(mOut.begin());

    if (!mHasTheirClock || isBefore(mTheirClock, clock))
    {
        mTheirClock = clock;
        mTheirClockAt = mNow;
        mHasTheirClock = true;
        if (held != 0xFFFFFFFFu)
        {
            const int sample = (int) (mNow - echo - held);
            if (sample >= 0 && sample < 20000)
                mPing = mPing < 0 ? sample : (mPing * 7 + sample) / 8;
        }
    }

    if (size == kDataHeader) //only confirms
        return;
    mMustConfirm = true;
    if (isBefore(sequence, mNextIn) || !isBefore(sequence, mNextIn + 2 * kWindow))
        return;
    mEarly[sequence] = std::string(data + kDataHeader, size - kDataHeader);
    std::map<unsigned int, std::string>::iterator it;
    while ((it = mEarly.find(mNextIn)) != mEarly.end())
    {
        mStream += it->second;
        mEarly.erase(it);
        ++mNextIn;
    }
}

//Sends what is new, and again what was not confirmed in time
void FriendLink::pump()
{
    unsigned int patience = mPing < 0 ? 400 : (unsigned int) mPing * 2 + 60;
    if (patience < 120) patience = 120;
    if (patience > 1000) patience = 1000;

    unsigned int count = 0;
    for (std::map<unsigned int, Chunk>::iterator it = mOut.begin(); it != mOut.end() && count < kWindow; ++it, ++count)
    {
        Chunk& chunk = it->second;
        if (chunk.sent && mNow - chunk.sentAt < patience)
            continue;
        sendData(it->first, chunk.data);
        chunk.sent = true;
        chunk.sentAt = mNow;
    }
    if (mMustConfirm || mNow - mLastSent >= kKeepAlive)
        sendData(mNextOut, "");
}

void FriendLink::update(unsigned int now)
{
    if (!mNow)
        mLastHello = now - kHelloEvery;
    mNow = now;

    if (mTransport->state() == FriendTransport::READY)
    {
        char buffer[kMaxPacket];
        FriendAddress from;
        int size = 0;
        for (int i = 0; i < 64 && (size = mTransport->receive(from, buffer, kMaxPacket)) > 0; ++i)
            handle(from, buffer, size);

        if (mNow - mLastHello >= kHelloEvery)
            sendHello();
        if (mState == ASKING && mNow - mLastAsk >= kAskEvery)
        {
            sendSimple(TYPE_ASK, mFriend, mSession);
            mLastAsk = mNow;
        }
        if (mState == CONNECTED && !mGoodbye)
            pump();
    }
    if (mState == CONNECTED && mGoodbye && mNow - mGoodbyeAt >= kListenOn)
        end(NEWS_LEFT);

    for (size_t i = mFriends.size(); i-- > 0;)
        if (mNow - mFriends[i].lastSeen > kForgetFriend)
            mFriends.erase(mFriends.begin() + i);
    if (mState == ASKING && mNow - mStartedAt > kNoAnswer)
    {
        sendSimple(TYPE_BYE, mFriend, mSession);
        end(NEWS_NO_ANSWER);
    }
    if (mState == ASKED && mNow - mLastHeard > kAskGone)
        end(NEWS_NONE);
}
