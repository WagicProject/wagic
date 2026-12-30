#ifndef _CACHE_ENGINE_H_
#define _CACHE_ENGINE_H_

#include "PrecompiledHeader.h"

#include "Threading.h"
#ifdef PSP
#include <JPicture.h>
#endif
#include <queue>
#include <set>


struct CacheRequest
{
    CacheRequest()
    {
    }

    CacheRequest(std::string inFilename, int inSubmode, int inCacheID)
        : filename(inFilename), submode(inSubmode), cacheID(inCacheID)
    {
    }

    std::string filename;
    int submode;
    int cacheID;
};

//how long the loader sleeps when it has nothing to load; a picture asked for waits that long at worst before its turn
const boost::posix_time::milliseconds kIdleTime(20);


class CardRetrieverBase
{
public:

    CardRetrieverBase(WCache<WCachedTexture,JTexture>& inCache)
        : mTextureCache(inCache)
    {
    }

    virtual ~CardRetrieverBase()
    {
    }

    virtual void QueueRequest(const std::string& inFilePath, int inSubmode, int inCacheID) = 0;

    // For a retriever that works a bit in every frame, on the main thread (SlicedCardRetriever)
    virtual void Work(unsigned int /*until*/) {}
    virtual void Cancel() {}
    virtual int Waiting() { return 0; }

protected:

    WCache<WCachedTexture,JTexture>& mTextureCache;
};

/*
**
*/
class UnthreadedCardRetriever : public CardRetrieverBase
{
public:

    UnthreadedCardRetriever(WCache<WCachedTexture,JTexture>& inCache)
        : CardRetrieverBase(inCache)
    {
        DebugTrace("Unthreaded version");
    }

    virtual ~UnthreadedCardRetriever()
    {
    }

    /*
    **  In a non-threaded model, simply pass on the request to the texture cache directly
    */
    void QueueRequest(const std::string& inFilePath, int inSubmode, int inCacheID)
    {
        mTextureCache.LoadIntoCache(inCacheID, inFilePath, inSubmode);
    }
};

#ifdef PSP
/*
** The PSP: no thread (neither the resource cache nor the file system could stand one), but the work is cut in slices. A picture of a card
** takes three or four frames in what is left of their time; until it is there the caller gets the back of a card, as before.
** Order: small pictures first, as they were asked for; then the large ones, the last one asked for first: screens draw the most
** important card last, and ask for it again in every frame.
*/
class SlicedCardRetriever : public CardRetrieverBase
{
public:

    SlicedCardRetriever(WCache<WCachedTexture,JTexture>& inCache)
        : CardRetrieverBase(inCache), mStage(IDLE), mAsked(0)
    {
    }

    void QueueRequest(const std::string& inFilePath, int inSubmode, int inCacheID)
    {
        if (mStage != IDLE && mCurrent.cacheID == inCacheID) return;
        size_t large = 0, oldest = 0;
        for (size_t i = 0; i < mRequests.size(); ++i)
        {
            if (mRequests[i].cacheID == inCacheID)
            {
                if (!(inSubmode & TEXTURE_SUB_THUMB)) mRequests[i].asked = ++mAsked;
                return;
            }
            if (mRequests[i].submode & TEXTURE_SUB_THUMB) continue;
            if (!large || mRequests[i].asked < mRequests[oldest].asked) oldest = i;
            ++large;
        }
        // The player went past those cards long ago
        if (large >= MOST_LARGE && !(inSubmode & TEXTURE_SUB_THUMB)) mRequests.erase(mRequests.begin() + oldest);
        else if (mRequests.size() >= MOST) return;
        mRequests.push_back(Request(inFilePath, inSubmode, inCacheID, ++mAsked));
    }

    // until: when to stop, on the clock of sceKernelGetSystemTimeLow()
    void Work(unsigned int until)
    {
        while ((mStage != IDLE || next()) && (int) (sceKernelGetSystemTimeLow() - until) < 0)
            step(until);
    }

    // The theme changes: what is on its way may be a picture of the old one
    void Cancel()
    {
        mRequests.clear();
        done(NULL, false);
    }

    int Waiting() { return (int) mRequests.size() + (mStage != IDLE ? 1 : 0); }

protected:
    enum { MOST = 40, MOST_LARGE = 8 };
    enum Stage { IDLE, FIND, LIST, READ, DECODE };

    struct Request : public CacheRequest
    {
        Request() : asked(0) {}
        Request(const std::string& path, int mode, int id, unsigned int when) : CacheRequest(path, mode, id), asked(when) {}
        unsigned int asked;
    };

    bool next()
    {
        if (mRequests.empty()) return false;
        size_t best = 0;
        for (size_t i = 1; i < mRequests.size(); ++i)
        {
            const bool small = (mRequests[i].submode & TEXTURE_SUB_THUMB) != 0, bestSmall = (mRequests[best].submode & TEXTURE_SUB_THUMB) != 0;
            if (small != bestSmall ? small : small ? mRequests[i].asked < mRequests[best].asked : mRequests[i].asked > mRequests[best].asked) best = i;
        }
        mCurrent = mRequests[best];
        mRequests.erase(mRequests.begin() + best);
        mStage = FIND;
        return true;
    }

    void step(unsigned int until)
    {
        switch (mStage)
        {
        case FIND: // opens the zip of the set
            mFile = WCachedTexture::cardPath(mCurrent.filename, mCurrent.submode);
            if (mFile.empty()) done(NULL, true);
            else mStage = LIST;
            break;
        case LIST: // the first picture of a set needs the list of its zip: 32 KB at a time
            if (JFileSystem::GetInstance()->IndexZipFile()) mStage = READ;
            break;
        case READ:
            mTextureCache.Cleanup();
            if (ramAvailableLineareMax() < MIN_CARD_RAM) done(NULL, false); // asked for again as long as it is on the screen
            // (the name once more: another zip could have been opened in between. If not, this costs nothing)
            else if (!mPicture.Open(WCachedTexture::cardPath(mCurrent.filename, mCurrent.submode).c_str(), WCachedTexture::cardMode(mCurrent.submode), WCachedTexture::cardFormat(mCurrent.submode))) done(NULL, true);
            else mStage = DECODE;
            break;
        case DECODE:
            if (mPicture.Step(&until))
            {
                JTexture * texture = mPicture.Take();
                done(texture, texture || ramAvailableLineareMax() >= MIN_CARD_RAM);
            }
            break;
        default:
            break;
        }
    }

    // remember: also that there is no picture (or a broken one), so that it is not looked for again
    void done(JTexture * texture, bool remember)
    {
        if (mStage != IDLE && remember)
        {
            WCachedTexture * item = NULL;
            if (texture)
            {
                item = NEW WCachedTexture;
                item->adopt(texture, mCurrent.filename, mCurrent.submode);
            }
            mTextureCache.Insert(mCurrent.cacheID, item);
        }
        mPicture.Close();
        mStage = IDLE;
    }

    std::vector<Request> mRequests;
    Request mCurrent;
    JPicture mPicture;
    std::string mFile;
    Stage mStage;
    unsigned int mAsked;
};
#endif

/**
** Threaded implementation. 
*/
class ThreadedCardRetriever : public CardRetrieverBase
{
public:

    ThreadedCardRetriever(WCache<WCachedTexture,JTexture>& inCache)
        : CardRetrieverBase(inCache), mProcessing(true)
    {
        DebugTrace("Threaded Version");
        mWorkerThread = boost::thread(ThreadProc, this);
    }

    virtual ~ThreadedCardRetriever()
    {
        LOG("Tearing down ThreadedCardRetriever");
        mProcessing = false;
        mWorkerThread.join();
    }

    void QueueRequest(const std::string& inFilePath, int inSubmode, int inCacheID)
    {
        boost::mutex::scoped_lock lock(mMutex);
        // mRequestLookup is used to prevent duplicate requests for the same id
        if (mRequestLookup.find(inCacheID) == mRequestLookup.end() && mTextureCache.cache.find(inCacheID) == mTextureCache.cache.end())
        {
#ifdef DOLOG
            std::ostringstream stream;
            stream << "Queueing request: " << inFilePath;
            LOG(stream.str().c_str());
#endif
            mRequestLookup.insert(inCacheID);
            mRequestQueue.push(CacheRequest(inFilePath, inSubmode, inCacheID));

            // capping the number of queued decodes to 7, as this is 
            // the maximum # of cards we display concurrently in the deck editor.
            if (mRequestQueue.size() > 7)
            {
                int cacheIDToRemove;
                while (mRequestQueue.size() > 7)
                {
                    // pop the older requests out of the queue
                    cacheIDToRemove = mRequestQueue.front().cacheID;
                    mRequestQueue.pop();
                    mRequestLookup.erase(cacheIDToRemove);

                    assert(mRequestLookup.size() - mRequestQueue.size() < 2);
                }
            }
        }
    }

protected:
    ThreadedCardRetriever();

    static void ThreadProc(void* inParam)
    {
        LOG("Entering ThreadedCardRetriever::ThreadProc");
        ThreadedCardRetriever* instance = reinterpret_cast<ThreadedCardRetriever*>(inParam);
        if (instance)
        {
            while (instance->mProcessing)
            {
                while (!instance->mRequestQueue.empty())
                {
                    CacheRequest request;
                    {
                        boost::mutex::scoped_lock lock(instance->mMutex);
                        request = instance->mRequestQueue.front();
                        instance->mRequestQueue.pop();
                    }

                    instance->mTextureCache.LoadIntoCache(request.cacheID, request.filename, request.submode);

                    {
                        boost::mutex::scoped_lock lock(instance->mMutex);
                        instance->mRequestLookup.erase(request.cacheID);
                    }

                    // not sure this is necessary, adding it to potentially prevent SIGHUP on the psp
                    // rumour has it that if a worker thread doesn't allow the main thread a chance to run, it can hang the unit
#ifdef PSP
                    boost::this_thread::sleep(boost::posix_time::milliseconds(10));
#endif
                }

                boost::this_thread::sleep(kIdleTime);
            }
        }
    }

    boost::thread mWorkerThread;

    std::queue<CacheRequest> mRequestQueue;
    std::set<int> mRequestLookup;
    boost::mutex mMutex;
    volatile bool mProcessing;

};




class CacheEngine
{
public:
    template <class T>
    static void Create(WCache<WCachedTexture,JTexture>& inCache)
    {
        LOG("Creating Card Retriever instance");
        sInstance = NEW T(inCache);
        ThreadedCardRetriever* test = dynamic_cast<ThreadedCardRetriever*>(sInstance);
        sIsThreaded = (test != NULL);
    }
    
    static CardRetrieverBase* Instance()
    {
        return sInstance;
    }
    
    static void Terminate()
    {
        SAFE_DELETE(sInstance);
    }
    
    static bool IsThreaded()
    {
        return sIsThreaded;
    }
    
    
    static CardRetrieverBase* sInstance;
    static bool sIsThreaded;
};

CardRetrieverBase* CacheEngine::sInstance = NULL;
bool CacheEngine::sIsThreaded = false;

#endif //_CACHE_ENGINE_H_
