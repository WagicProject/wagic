#ifndef _DUELLAYERS_H_
#define _DUELLAYERS_H_

#include "GuiLayers.h"

class MTGGuiHand;
class MTGGuiPlay;
class ActionLayer;
class ActionStack;
class DamageResolverLayer;
class GuiHandSelf;
class GuiHandOpponent;
class GuiCombat;
class GuiAvatars;
class CardSelectorBase;
class CardSelector;
struct Pos;
class MTGGamePhase;
class Interruptible;

class DuelLayers
{
protected:
    int nbitems;
    vector<GuiLayer*> objects;
    vector<Pos*> waiters;
    GuiCombat* combat;
    ActionLayer* action;
    ActionStack* stack;
    GuiHandSelf *hand;
    GuiAvatars * avatars;
    GameObserver* observer;
    MTGGamePhase* phaseHandler;
    int mPlayerViewIndex;
    CardSelector* mCardSelector;

    //Looking is always possible, acting is not. When it becomes the player's move, a button that was pressed to look does not act
    const Interruptible * mQuestion; //what the player is asked about
    float mWaited; //since the player could act
    bool mHasLooked; //in that time
    float mSettle; //the buttons do nothing yet
    unsigned int mHeld; //buttons that were down when it became the player's move: they have to be let go first
    void settle(bool isQuestion);
    bool isSettled(JButton key);
    void updateLooking(float dt, bool playerInput);

    int mPassedTurn; //the turn that is being passed, or -1
    int mPassedPhase; //where that began
    float mPassTime;
    string mPassNote; //why it stopped where it did
    float mNoteTime;
    bool needsPlayer();
    void updatePassing(float dt, bool playerInput);
    void renderPassing();
    bool renderResponding();

public:
    DuelLayers(GameObserver* go, int playerViewIndex = 0);
    virtual ~DuelLayers();

    ActionLayer * actionLayer();
    ActionStack * stackLayer();
    GuiCombat * combatLayer();
    GuiAvatars * GetAvatars();
    MTGGamePhase* getPhaseHandler() {return phaseHandler;};
    virtual void Update(float dt, Player * player);
    void CheckUserInput(int isAI);
    void look(JButton key); //a button of a player who can't act now: only what is seen changes, never the duel
    bool mayPassTurn();
    void passTurn(); //the player ends the own turn, step by step: the opponent may answer in each as always
    bool isPassingTurn() const { return mPassedTurn >= 0; }
    void Render();
    void Add(GuiLayer * layer);
    void Remove();
    int receiveEvent(WEvent * e);
    float RightBoundary();
    int getPlayerViewIndex(){ return mPlayerViewIndex; };
    Player* getRenderedPlayer();
    Player* getRenderedPlayerOpponent();
    CardSelectorBase* getCardSelector();
    bool isHandOpen() const;
    GameObserver* getObserver(){ return observer; };
};

#include "ActionLayer.h"
#include "GameObserver.h"
#include "MTGGamePhase.h"
#include "ActionStack.h"
#include "Damage.h"

#endif
