#include "PrecompiledHeader.h"

#include "DeckManager.h"
#include "Player.h"
#include <JRenderer.h>

void DeckManager::updateMetaDataList(vector<DeckMetaData *> * refList, bool isAI)
{
    if (refList)
    {
        vector<DeckMetaData *> * inputList = isAI ? &aiDeckOrderList : &playerDeckOrderList;
        for (size_t i = 0; !isAI && i < inputList->size(); ++i)
            if (std::find(refList->begin(), refList->end(), (*inputList)[i]) == refList->end())
                unlistedDecks.push_back((*inputList)[i]);
        inputList->clear();
        inputList->assign(refList->begin(), refList -> end());
    }
}

namespace
{
    const char * const kRecentDecksFile = "deck_recent.txt";
    const size_t kMaxRecentDecks = 200;
}

vector<int> DeckManager::RecentPlayerDecks()
{
    vector<int> result;
    std::string contents;
    if (!JFileSystem::GetInstance()->readIntoString(options.profileFile(kRecentDecksFile), contents))
        return result;
    std::stringstream stream(contents);
    int id = 0;
    while (result.size() < kMaxRecentDecks && (stream >> id))
        if (id > 0 && std::find(result.begin(), result.end(), id) == result.end())
            result.push_back(id);
    return result;
}

void DeckManager::MarkPlayerDeckUsed(int deckId)
{
    if (deckId <= 0)
        return;
    vector<int> recent = RecentPlayerDecks();
    if (recent.size() && recent[0] == deckId)
        return; //already the first one: nothing to write
    recent.erase(std::remove(recent.begin(), recent.end(), deckId), recent.end());
    recent.insert(recent.begin(), deckId);

    std::ofstream file;
    if (JFileSystem::GetInstance()->openForWrite(file, options.profileFile(kRecentDecksFile)))
    {
        for (size_t i = 0; i < recent.size(); ++i)
            file << recent[i] << "\n";
        file.close();
    }
}

void DeckManager::ForgetPlayerDeck(int deckId)
{
    const vector<int> recent = RecentPlayerDecks();
    std::ofstream file;
    if (recent.empty() || !JFileSystem::GetInstance()->openForWrite(file, options.profileFile(kRecentDecksFile)))
        return;
    for (size_t i = 0; i < recent.size(); ++i)
        if (recent[i] != deckId)
            file << recent[i] - (recent[i] > deckId ? 1 : 0) << "\n";
    file.close();
}

vector<DeckMetaData *> * DeckManager::getPlayerDeckOrderList()
{
    return &playerDeckOrderList;
}

vector<DeckMetaData *> * DeckManager::getAIDeckOrderList()
{
    return &aiDeckOrderList;
}

/*
** Predicate helper for getDeckMetadataByID()
*/
struct DeckIDMatch
{
    DeckIDMatch(int id) : mID(id)
    {
    }

    bool operator() (DeckMetaData* inPtr)
    {
        return inPtr->getDeckId() == mID;
    }

    int mID;
};

DeckMetaData* DeckManager::getDeckMetaDataById( int deckId, bool isAI )
{
    DeckMetaData* deck = NULL;
    std::vector<DeckMetaData *>& deckList = isAI ? aiDeckOrderList : playerDeckOrderList;

    std::vector<DeckMetaData *>::iterator pos = find_if(deckList.begin(), deckList.end(), DeckIDMatch(deckId));
    if (pos != deckList.end())
    {
        deck = *pos;
    }
    else
    {
        ostringstream deckFilename;
        string filepath;
        if ( isAI )
            filepath = options.profileFile( "ai/baka/"); 
        else
            filepath = options.profileFile( "" );
            
        deckFilename << filepath << "/deck" << deckId << ".txt";
        if (!isAI)
            deck = getDeckMetaDataByFilename(deckFilename.str(), false);
        if (!deck)
        {
            AddMetaData( deckFilename.str(), isAI );
            deck = deckList.back();
        }
    }
    return deck;
}

/*
** Predicate helper for getDeckMetadataByFilename()
*/
struct DeckFilenameMatch
{
    DeckFilenameMatch(const std::string& filename) : mFilename(filename)
    {
    }

    bool operator() (DeckMetaData* inPtr)
    {
        return inPtr->getFilename() == mFilename;
    }

    std::string mFilename;
};

DeckMetaData* DeckManager::getDeckMetaDataByFilename(const string& filename, bool isAI)
{
    if (isAI)
        return readAiDeck(filename) ? aiDecks[filename] : NULL;

    DeckMetaData* deck = NULL;
    std::vector<DeckMetaData *>& deckList = playerDeckOrderList;

    std::vector<DeckMetaData *>::iterator pos = find_if(deckList.begin(), deckList.end(), DeckFilenameMatch(filename));
    if (pos != deckList.end())
    {
        deck = *pos;
    }
    else
    {
        pos = find_if(unlistedDecks.begin(), unlistedDecks.end(), DeckFilenameMatch(filename));
        if (pos != unlistedDecks.end())
        {
            deck = *pos;
            unlistedDecks.erase(pos);
            deckList.push_back(deck);
        }
        else if ( FileExists( filename) )
        {
            AddMetaData( filename, isAI );
            deck = deckList.back();
        }
    }
    return deck;
}

bool DeckManager::readAiDeck(const string& filename)
{
    if (aiDecks.find(filename) != aiDecks.end())
        return true;
    if (!FileExists(filename))
        return false;
    DeckMetaData * deck = NEW DeckMetaData(filename, true);
    aiDecks[filename] = deck;
    aiDeckStatsMap.insert(make_pair(filename, new StatsWrapper(deck->getDeckId())));
    return true;
}

void DeckManager::readAhead(int count)
{
    if (mNextAhead > count)
        return;
    std::ostringstream filename;
    filename << "ai/baka/deck" << mNextAhead << ".txt";
    if (readAiDeck(filename.str()))
        ++mNextAhead;
    else
        mNextAhead = 1000000; //that was the last one
}

bool DeckManager::readOwnAhead()
{
    if (!mNextOwn)
        return false;
    std::ostringstream filename;
    filename << options.profileFile() << "/deck" << mNextOwn << ".txt";
    if (getDeckMetaDataByFilename(filename.str(), false))
        ++mNextOwn;
    else
        mNextOwn = 0;
    return mNextOwn != 0;
}

void DeckManager::AddMetaData( const string& filename, bool isAI )
{
    if (isAI)
    {
        DeckMetaData * deck = NULL;
        if (readAiDeck(filename))
            deck = aiDecks[filename];
        else
            deck = aiDecks[filename] = NEW DeckMetaData(filename, true);
        aiDeckOrderList.push_back(deck);
    }
    else
    {
        playerDeckOrderList.push_back ( NEW DeckMetaData( filename, isAI ) );
        playerDeckStatsMap.insert( make_pair( filename.c_str(), new StatsWrapper( playerDeckOrderList.back()->getDeckId()) ));
    }
}

void DeckManager::DeleteMetaData( const string& filename, bool isAI )
{
    map<string, StatsWrapper *>::iterator it;
    vector<DeckMetaData *>::iterator metaDataIter;

    if (isAI)
    {
        //only out of the list: what was read of it stays (aiDecks)
        for( metaDataIter =  mInstance->aiDeckOrderList.begin(); metaDataIter !=  mInstance->aiDeckOrderList.end(); ++metaDataIter)
        {
            if ((*metaDataIter)->getFilename() == filename)
            {
                aiDeckOrderList.erase(metaDataIter);
                break;
            }
        }
    }
    else 
    {
        it = playerDeckStatsMap.find(filename);
        if (it != playerDeckStatsMap.end())
        {
            SAFE_DELETE(it->second);
            playerDeckStatsMap.erase(it);
        }

        for( metaDataIter =  mInstance->playerDeckOrderList.begin(); metaDataIter !=  mInstance->playerDeckOrderList.end(); ++metaDataIter)
        {
            if ((*metaDataIter)->getFilename() == filename)
            {
                SAFE_DELETE( *metaDataIter );
                playerDeckOrderList.erase(metaDataIter);
                break;
            }
        }
        metaDataIter = find_if(unlistedDecks.begin(), unlistedDecks.end(), DeckFilenameMatch(filename));
        if (metaDataIter != unlistedDecks.end())
        {
            SAFE_DELETE( *metaDataIter );
            unlistedDecks.erase(metaDataIter);
        }
    }
}


StatsWrapper * DeckManager::getExtendedStatsForDeckId( int deckId, MTGAllCards *collection, bool isAI )
{
    DeckMetaData *selectedDeck = getDeckMetaDataById( deckId, isAI );
    if (selectedDeck == NULL)
    {
        ostringstream deckName;
        deckName << options.profileFile() << "/deck" << deckId << ".txt";
        map<string, StatsWrapper*>* statsMap = isAI ? &aiDeckStatsMap : &playerDeckStatsMap;
        StatsWrapper * stats = NEW StatsWrapper( deckId );      
        statsMap->insert( make_pair(deckName.str(), stats));
        return stats;
    }
    return getExtendedDeckStats( selectedDeck, collection, isAI);
}


StatsWrapper * DeckManager::getExtendedDeckStats( DeckMetaData *selectedDeck, MTGAllCards *collection, bool isAI )
{
    StatsWrapper* stats = NULL;

    string deckName = selectedDeck?selectedDeck->getFilename():"";
    int deckId = selectedDeck?selectedDeck->getDeckId():0;

    map<string, StatsWrapper*>* statsMap = isAI ? &aiDeckStatsMap : &playerDeckStatsMap;
    if ( statsMap->find(deckName) == statsMap->end())
    {
        stats = NEW StatsWrapper(deckId);
        stats->updateStats( deckName, collection);
        statsMap->insert( make_pair(deckName, stats));
    }
    else
    {
        stats = statsMap->find(deckName)->second;
        if ( stats->needUpdate )
            stats->updateStats( deckName, collection );
    }
    return stats;
}


DeckManager * DeckManager::mInstance = NULL;

void DeckManager::EndInstance()
{
    SAFE_DELETE(mInstance);
}

DeckManager* DeckManager::GetInstance()
{
    if (!mInstance)
    {
        mInstance = NEW DeckManager();
    }

    return mInstance;
}

//  p1 is assumed to be the player you want stats for
//  p2 is the opponent
int DeckManager::getDifficultyRating(Player *statsPlayer, Player *player)
{
    if(player->deckFile != "")
    {
        DeckMetaData *meta = getDeckMetaDataByFilename(player->deckFile, (player->isAI() == 1) );

        if (meta)
        {
            if (meta->mPlayerDeck != statsPlayer->GetCurrentDeckStatsFile())
                meta->Invalidate();
            meta->mPlayerDeck = statsPlayer->GetCurrentDeckStatsFile();
            meta->mStatsFilename = player->deckFileSmall;
            meta->LoadStats();
        }
        return meta ? meta->getDifficulty() : (int) NORMAL; //no file: a deck of a draft
    }
    else
        return EASY;
}

DeckManager::~DeckManager()
{
    map<string, StatsWrapper *>::iterator it;
    vector<DeckMetaData *>::iterator metaDataIter;
    
    for (it = aiDeckStatsMap.begin(); it != aiDeckStatsMap.end(); it++){
        SAFE_DELETE(it->second);
    }
    for (it = playerDeckStatsMap.begin(); it != playerDeckStatsMap.end(); it++){
        SAFE_DELETE(it->second);
    }

    for (map<string, DeckMetaData*>::iterator deck = aiDecks.begin(); deck != aiDecks.end(); ++deck)
    {
        SAFE_DELETE(deck->second);
    }
    aiDecks.clear();
    
    for( metaDataIter = playerDeckOrderList.begin(); metaDataIter !=  playerDeckOrderList.end(); ++metaDataIter)
    {
        SAFE_DELETE( *metaDataIter );
    }
    for (size_t i = 0; i < unlistedDecks.size(); ++i)
        SAFE_DELETE(unlistedDecks[i]);
    unlistedDecks.clear();
    
    aiDeckOrderList.clear();
    playerDeckOrderList.clear();
    aiDeckStatsMap.clear();
    playerDeckStatsMap.clear();
}
