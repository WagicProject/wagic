#ifndef _UNLOCKPROGRESS_H_
#define _UNLOCKPROGRESS_H_

#include <string>
#include <vector>
#include "GameApp.h"

class Player;

/**
 How new opponents and new sets are earned.

 Opponents: after every 3 wins against the computer, the next locked opponent challenges the player.
 Beating them unlocks them, and the locked set most of their deck comes from. The player also gets a copy of their deck. A challenger who won waits
 in the list of opponents ("Challenger approaches") until beaten.

 Sets: every duel against the computer fills a bar (2 for a win, 1 for a loss). When it is full,
 the player picks one of three locked sets.
 */
class UnlockProgress
{
public:
    enum
    {
        kWinsPerChallenger = 3,
        kPointsPerSet = 5,
        kPointsForWin = 2,
        kPointsForLoss = 1,
        kSetsOffered = 3
    };

    //What the duel that just ended changed
    struct Result
    {
        int wins; //wins counted towards the next challenger, after this duel
        int points; //how full the bar of the next set is, after this duel
        bool counted; //false: the duel was not against the computer, nothing to show
        int challenger; //a challenger arrived with this win: the number of their deck
        int unlockedDeck; //the challenger was beaten: the number of their deck
        std::string unlockedDeckName;
        int copiedCards; //the player also got a copy of that deck: how many cards. 0: it could not be saved
        int unlockedSet;
        std::string unlockedSetName; //the set that came with the challenger, if any
        Result() : wins(0), points(0), counted(false), challenger(0), unlockedDeck(0), copiedCards(0), unlockedSet(-1) {}
    };

    static Result duelEnded(bool won, Player * opponent, GameType type);

    //The number of the deck of the challenger that waits for the player, 0 if there is none
    static int challenger(GameType type);
    //The player has enough points to pick a set, and there is one left to pick
    static bool setChoiceDue();
    static int points();
    static std::vector<int> lockedSets();
    static void setChosen(int setId);

    //The two bars of the screen after a duel. x is their left side
    static void renderProgress(const Result& result, float x, float y);

private:
    static void load(int& wins, int& points);
    static void save(int wins, int points);
    static int nextLockedDeck(GameType type);
    static int unlockSetOfDeck(Player * opponent);
};

/** "Choose a new set": three packs side by side, the player takes one */
class SetChooser
{
public:
    SetChooser();
    bool empty() const { return mSets.empty(); }
    int selectedSet() const { return empty() ? -1 : mSets[mSelected]; }
    //True once the player is done with it
    bool Update(float dt);
    void Render();

private:
    std::vector<int> mSets;
    std::vector<std::string> mPictures;
    int mSelected;
    bool mTaken;
    float mAge;
};

#endif
