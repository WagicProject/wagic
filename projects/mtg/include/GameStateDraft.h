#ifndef _GAME_STATE_DRAFT_H_
#define _GAME_STATE_DRAFT_H_

#include "Tip.h"
#include "Draft.h"
#include "DraftView.h"
#include "GameState.h"

class BoosterOpening;
class PlayerData;

/** A draft from the first card to the last prize: the packs, the deck, the three duels. It can be left at any moment, and goes on
    where it was (Play > Draft) */
class GameStateDraft: public GameState
{
public:
    enum { MONEY_FOR_ALL = 1000 }; //for three wins, on top of the packs

    GameStateDraft(GameApp * parent);
    virtual ~GameStateDraft();

    virtual void Start();
    virtual void End();
    virtual void Update(float dt);
    virtual void Render();

    static string file();
    static int price(); //of three packs; the first draft is free
    static string setName(const string& id);
    static void keepCards(Draft& draft); //what the player took goes into the collection, once
    static string status(const Draft& draft); //"Pack 2, card 5"

private:
    Tip mTip; //the first time a new player is here
    enum Screen { PICK, CARDS, BUILD, TABLE, OPENING };
    enum { GRID = 5 };

    Draft mDraft;
    Screen mScreen;
    bool mLeaving;

    size_t mCursor;
    vector<int> mNext; //the pack after this one: its pictures are loaded while the player thinks
    float mAge, mStill, mTime; //since this pack came, since the cursor moved
    int mWait;
    int mFlyId;
    float mFlyX, mFlyY, mFly;

    DraftView mView; //the cards taken, and the deck
    BoosterOpening * mOpening;
    float mDeal; //since the cards of a new pack began to come to their places; below 0: they are there
    int mLanded; //how many of them were heard
    bool mFanfare;

    void enter(Screen screen);
    void leave(int state);
    void newPack();
    void load();
    int selected() const;
    void updatePick(JButton key);
    void updateTable(JButton key);
    void settle();
    void openPrize();
    void openPack();
    float leavesAt(size_t place) const; //when this card leaves the pile, and when all of them are there
    float dealEnd() const;
    void updateDeal(float dt, JButton key);
    void renderDeal();
    void startDuel();
    void renderPick();
    void renderTable();
};

#endif
