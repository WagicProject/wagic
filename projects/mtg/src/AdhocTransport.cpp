#include "PrecompiledHeader.h"

#include "FriendLink.h"

#ifdef PSP

#include <pspkernel.h>
#include <pspnet.h>
#include <pspnet_adhoc.h>
#include <pspnet_adhocctl.h>
#include <psputility.h>
#include <pspwlan.h>
#include <string.h>

/**
 * The wireless of the PSP. An emulator (PPSSPP) carries it over the internet.
 * Getting on the air can take seconds, so a thread does it, and comes back on the air by itself if the connection is lost.
 */

class AdhocTransport: public FriendTransport
{
public:
    AdhocTransport() :
        mState(STARTING), mStop(false), mSocket(-1), mThread(-1)
    {
        mLock = sceKernelCreateSema("friend", 0, 1, 1, NULL);
        mThread = sceKernelCreateThread("friend", AdhocTransport::run, kPriority, 0x2000, PSP_THREAD_ATTR_USER, NULL);
        AdhocTransport * self = this;
        if (mThread < 0 || sceKernelStartThread(mThread, sizeof(self), &self) < 0)
            mState = UNREACHABLE;
    }

    virtual ~AdhocTransport()
    {
        mStop = true;
        if (mThread >= 0)
        {
            sceKernelWaitThreadEnd(mThread, NULL);
            sceKernelDeleteThread(mThread);
        }
        sceKernelDeleteSema(mLock);
    }

    virtual State state()
    {
        return mState;
    }

    virtual void send(const FriendAddress& to, const char * data, int size)
    {
        if (mState != READY)
            return;
        sceKernelWaitSema(mLock, 1, NULL);
        if (mSocket >= 0)
        {
            unsigned char address[8];
            memcpy(address, to.bytes, sizeof(to.bytes));
            sceNetAdhocPdpSend(mSocket, address, kPort, (void *) data, size, 0, 1);
        }
        sceKernelSignalSema(mLock, 1);
    }

    virtual int receive(FriendAddress& from, char * data, int max)
    {
        if (mState != READY)
            return 0;
        int size = 0;
        sceKernelWaitSema(mLock, 1, NULL);
        if (mSocket >= 0)
        {
            unsigned char address[8];
            unsigned short port = 0;
            int length = max;
            if (sceNetAdhocPdpRecv(mSocket, address, &port, data, &length, 0, 1) >= 0 && length > 0)
            {
                memcpy(from.bytes, address, sizeof(from.bytes));
                size = length;
            }
        }
        sceKernelSignalSema(mLock, 1);
        return size;
    }

private:
    static const unsigned short kPort = 0x5747;
    static const int kBuffer = 0x4000;
    static const int kTick = 100; //milliseconds
    static const int kPriority = 0x18; //before the game (0x20), which may leave no time for others. These threads sleep nearly always

    static int run(SceSize, void * argument)
    {
        (*(AdhocTransport **) argument)->work();
        return 0;
    }

    void pause(int milliseconds)
    {
        for (; milliseconds > 0 && !mStop; milliseconds -= kTick)
            sceKernelDelayThread(kTick * 1000);
    }

    void work()
    {
        while (!mStop)
        {
            if (!sceWlanGetSwitchState()) //it can be switched on while the player reads how
            {
                mState = NO_WIRELESS;
                pause(500);
                continue;
            }
            mState = STARTING;
            stayOnAir();
        }
        mState = OFF;
    }

    void stayOnAir()
    {
        sceUtilityLoadModule(PSP_MODULE_NET_COMMON);
        sceUtilityLoadModule(PSP_MODULE_NET_ADHOC);
        struct productStruct product;
        memset(&product, 0, sizeof(product));
        memcpy(product.product, "WAGIC0001", sizeof(product.product));
        if (sceNetInit(0x10000, kPriority, 0x1000, kPriority, 0x1000) >= 0)
        {
            if (sceNetAdhocInit() >= 0)
            {
                if (sceNetAdhocctlInit(0x2000, kPriority, &product) >= 0)
                {
                    talk();
                    sceNetAdhocctlDisconnect();
                    sceNetAdhocctlTerm();
                }
                sceNetAdhocTerm();
            }
            sceNetTerm();
        }
        sceUtilityUnloadModule(PSP_MODULE_NET_ADHOC);
        sceUtilityUnloadModule(PSP_MODULE_NET_COMMON);
        if (!mStop)
        {
            mState = UNREACHABLE;
            pause(2000);
        }
    }

    void talk()
    {
        int waited = 0, sinceJoin = kJoinEvery;
        while (!mStop && sceWlanGetSwitchState())
        {
            int air = 0;
            sceNetAdhocctlGetState(&air);
            if (air == 1)
            {
                waited = 0;
                if (mSocket < 0)
                    openSocket();
                if (mSocket >= 0)
                    mState = READY;
            }
            else
            {
                closeSocket();
                mState = waited > kTooLong ? UNREACHABLE : STARTING;
                waited += kTick;
                if (air == 0 && sinceJoin >= kJoinEvery)
                {
                    char group[8];
                    memset(group, 0, sizeof(group));
                    memcpy(group, "WAGIC", 5);
                    sceNetAdhocctlConnect(group);
                    sinceJoin = 0;
                }
            }
            sinceJoin += kTick;
            pause(kTick);
        }
        mState = STARTING;
        closeSocket();
    }

    void openSocket()
    {
        unsigned char address[8];
        memset(address, 0, sizeof(address));
        sceWlanGetEtherAddr(address);
        sceKernelWaitSema(mLock, 1, NULL);
        mSocket = sceNetAdhocPdpCreate(address, kPort, kBuffer, 0);
        if (mSocket <= 0)
            mSocket = -1;
        sceKernelSignalSema(mLock, 1);
    }

    void closeSocket()
    {
        sceKernelWaitSema(mLock, 1, NULL);
        if (mSocket >= 0)
            sceNetAdhocPdpDelete(mSocket, 0);
        mSocket = -1;
        sceKernelSignalSema(mLock, 1);
    }

    static const int kJoinEvery = 4000, kTooLong = 12000; //milliseconds

    volatile State mState;
    volatile bool mStop;
    volatile int mSocket;
    SceUID mThread, mLock;
};

bool FriendTransport::isAvailable()
{
    return true;
}

FriendTransport * FriendTransport::create()
{
    return new AdhocTransport();
}

std::string FriendTransport::nickname()
{
    char name[128];
    if (sceUtilityGetSystemParamString(PSP_SYSTEMPARAM_ID_STRING_NICKNAME, name, sizeof(name)) < 0)
        return "";
    name[sizeof(name) - 1] = 0;
    return name;
}

#else

//The other versions of the game don't have this yet: the menu doesn't offer it there
bool FriendTransport::isAvailable()
{
    return false;
}

FriendTransport * FriendTransport::create()
{
    return NULL;
}

std::string FriendTransport::nickname()
{
    return "";
}

#endif
