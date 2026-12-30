#ifndef _DECK_MANAGER_H
#define _DECK_MANAGER_H

#include <string>
#include <vector>

#include "DeckMetaData.h"

using namespace std;

class DeckManager
{
private:
    vector<DeckMetaData*> playerDeckOrderList;
    vector<DeckMetaData*> aiDeckOrderList;
    vector<DeckMetaData*> unlistedDecks; //the player's decks that were read, but are not in the last list shown (commander decks)
    //Every opponent's deck file read so far, by name. (The list above only has those of the last list shown: going from
    //one format to another used to read a hundred files again)
    map<string, DeckMetaData*> aiDecks;
    int mNextAhead, mNextOwn;
    bool readAiDeck(const string& filename);
    map<string, StatsWrapper*> playerDeckStatsMap;
    map<string, StatsWrapper*> aiDeckStatsMap;

    static DeckManager *mInstance;

public:
    DeckManager() : mNextAhead(1), mNextOwn(1)
    {
        //private constructor
    }

    void updateMetaDataList(vector<DeckMetaData*>* refList, bool isAI);
    vector<DeckMetaData*> * getPlayerDeckOrderList();
    vector<DeckMetaData*> * getAIDeckOrderList();

    //Reads one of the opponents' decks that were not read yet, up to that number: called while the player is in the
    //menus before the list of opponents, which then has nothing left to read
    void readAhead(int count);
    //The same for the player's decks. False: all were read. Not while a list of them is shown
    bool readOwnAhead();

    void AddMetaData( const std::string& filename, bool isAI);
    void DeleteMetaData( const std::string& filename, bool isAI);
    DeckMetaData* getDeckMetaDataById(int deckId, bool isAI);
    DeckMetaData* getDeckMetaDataByFilename(const std::string& filename, bool isAI);
    StatsWrapper* getExtendedStatsForDeckId(int deckId, MTGAllCards* collection, bool isAI);
    StatsWrapper* getExtendedDeckStats(DeckMetaData* selectedDeck, MTGAllCards* collection, bool isAI);

    //The player's decks that were played, the last one first (kept in the profile)
    static vector<int> RecentPlayerDecks();
    static void MarkPlayerDeckUsed(int deckId);
    static void ForgetPlayerDeck(int deckId); //it was deleted: those after it move down a number

    static DeckManager* GetInstance();
    static void EndInstance();

    //convenience method to get the difficulty rating between two decks.  This should be refined a little more
    //since the eventual move of all deck meta data should be managed by this class

    int getDifficultyRating(Player *statsPlayer, Player *player);
    
    ~DeckManager();

};

#endif //_DECK_MANAGER_H
