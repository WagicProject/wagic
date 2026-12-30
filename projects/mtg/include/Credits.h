#ifndef _CREDITS_H_
#define _CREDITS_H_

#include <vector>
#include <string>
#include <JGE.h>
#include "WFont.h"
#include <time.h>
#include "Player.h"

class GameApp;
class DeckStats;
class ChallengeList;

using namespace std;

class Unlockable
{
private:
    map <string, string>mValues;
public:
    Unlockable();
    void setValue(string, string);
    string getValue(string);
    bool isUnlocked();
    bool tryToUnlock(GameObserver * game);
    static void load();
    static map <string, Unlockable *> unlockables;
    static void Destroy();
};


#include "UnlockProgress.h"

class CreditBonus
{
public:
    int value;
    string text;
    bool completedChallenge;
    CreditBonus(int _value, string _text, bool challenge = false);
    void Render(float x, float y, WFont * font, float part = 1);
};

class Credits
{
private:
    time_t gameLength;
    string giveTrophies();
    void announce(const string& option, const string& picture);
    int isDifficultyUnlocked(DeckStats * stats);
    int isEvilTwinUnlocked();
    int isCommanderUnlocked();
    int isRandomDeckUnlocked();
    void noteTrophy(const string& option, bool wasOpen);
    string mTrophy; //the trophy of this duel in one line, for when something greater is announced
    string unlockedTextureName;
    JQuadPtr GetUnlockedQuad(string texturename);
    bool mTournament;
    bool mMatch;
    bool mPlayerWin;
    int mGamesWon;
    int mGamesPlayed;
    int mMatchesWon;
    int mMatchesPlayed;
    float mCountTime; //the winnings are counted out line by line, a coin at a time: for how long now
    int mCoinsHeard;
    bool mCounted;
#ifdef PSP
    int mSymbol, mFirstLine;
    float mRevealAge;
    bool mCheckedRewards, mChoiceDue, mSetTip;
    void revealSet(int id);
    void renderAward();
#endif
    int countedLines() const;
    float countedPart(int line, float * start = NULL, int * coins = NULL) const;
public:
    void Update(float dt);
    bool counting() const;
    void finishCounting();
#ifdef PSP
    bool choiceDue() const { return mChoiceDue; }
    void setChosen(int id);
    void scrollRewards(int direction);
#endif
    int value;
    Player * p1, *p2;
    GameObserver* observer;
    GameApp * app;
    int showMsg;
    UnlockProgress::Result progress; //new opponents and sets: what this duel changed
    int unlocked;
    string unlockedString;
    vector<CreditBonus *> bonus;
    Credits();
    ~Credits();
    string challengeNote; //about a challenge that is not among the winnings
    void compute(GameObserver* observer, GameApp * _app, ChallengeList * challenges);
    void computeTournament(GameObserver* g, GameApp * _app,bool tournament,bool match, bool playerWin,int gamesWon,int gamesPlayed,int matchesWon,int matchesPlayed);
    void Render();
    static int unlockRandomSet(bool force = false);
    static int unlockSetByName(string name);
    static int addCreditBonus(int value);
    static int addCardToCollection(int cardId, MTGDeck * collection);
    static int addCardToCollection(int cardId);
};

#endif
