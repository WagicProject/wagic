/*
*  Wagic, The Homebrew ?! is licensed under the BSD license
*  See LICENSE in the Folder's root
*  http://wololo.net/wagic/
*/

#ifndef _SPELLSTACK_H_
#define _SPELLSTACK_H_

#define MAX_SPELL_TARGETS 10


#define ACTION_SPELL 10
#define ACTION_DAMAGE 11
#define ACTION_DAMAGES 12
#define ACTION_NEXTGAMEPHASE 13
#define ACTION_DRAW 14
#define ACTION_PUTINGRAVEYARD 15
#define ACTION_ABILITY 16

#define NOT_RESOLVED -2
#define RESOLVED_OK 1
#define RESOLVED_NOK -1

#include "PlayGuiObject.h"
#include "GuiLayers.h"
#include "TargetsList.h"
#include "Targetable.h"

#include "WResource_Fwd.h"

class GuiLayer;
class PlayGuiObject;
class MTGCardInstance;
class GameObserver;
class Player;
class Damageable;
class MTGAbility;
class Targetable;
class DamageStack;
class ManaCost;
class TargetChooser;
class CardSelector;

class Interruptible: public PlayGuiObject, public Targetable
{
public:
    int state, display;
    MTGCardInstance * source;
    virtual void Entering()
    {
        mHasFocus = true;
    }
    
    virtual bool Leaving(JButton)
    {
        mHasFocus = false;
        return true;
    }

    virtual bool ButtonPressed()
    {
        return true;
    }

    virtual int resolve()
    {
        return 0;
    }
    
    virtual void Render()
    {
    }
    
    Interruptible(GameObserver* observer, int inID = 0, bool hasFocus = false)
        : PlayGuiObject(40, 0.0f, 0.0f, inID, hasFocus), Targetable(observer), state(NOT_RESOLVED), display(0), source(NULL)
    {
    }
    
    virtual const string getDisplayName() const;
    virtual MTGCardInstance * card() const { return NULL; } //the card to read
    void Render(MTGCardInstance * source, JQuad * targetQuad, string alt1, string alt2, string action, int aType = 0, vector<JQuadPtr> targetIcons = vector<JQuadPtr>());
    
    virtual int receiveEvent(WEvent *)
    {
        return 0;
    }

#if defined (WIN32) || defined (LINUX) || defined (IOS)
    virtual void Dump();
#endif

protected:
    float GetVerticalTextOffset() const;
};

class NextGamePhase: public Interruptible
{
public:
    bool answered; //a spell or an ability came before the phase could end
    int resolve();
    bool extraDamagePhase();
    void Render();
    virtual ostream& toString(ostream& out) const;
    virtual const string getDisplayName() const;
    NextGamePhase(GameObserver* observer, int id);
};

class Spell: public Interruptible
{
protected:

public:
    MTGGameZone * from;
    TargetChooser * tc;
    ManaCost * cost;
    int payResult;
    int computeX(MTGCardInstance * card);
    Spell(GameObserver* observer, MTGCardInstance* _source);
    Spell(GameObserver* observer, int id, MTGCardInstance* _source, TargetChooser *_tc, ManaCost * _cost, int payResult);
    ~Spell();
    int resolve();
    void Render();
    bool FullfilledAlternateCost(const int &costType);
    MTGCardInstance * card() const { return source; }
    const string getDisplayName() const;
    virtual ostream& toString(ostream& out) const;
    MTGCardInstance * getNextCardTarget(MTGCardInstance * previous = 0);
    Player * getNextPlayerTarget(Player * previous = 0);
    Damageable * getNextDamageableTarget(Damageable * previous = 0);
    Interruptible * getNextInterruptible(Interruptible * previous, int type);
    Spell * getNextSpellTarget(Spell * previous = 0);
    Damage * getNextDamageTarget(Damage * previous = 0);
    Targetable * getNextTarget(Targetable * previous = 0);
    int getNbTargets();
};

class StackAbility: public Interruptible
{
public:
    MTGAbility * ability;
    int amount; //"that much" of a trigger: two lifelinkers hit together, and each trigger has its own
    int dealing; //the combat damage (GameObserver::dealing) it triggered on
    MTGCardInstance * card() const;
    vector<Targetable *> targets; //each use has its own: the ability itself knows only the last ones (Goblin Bombardment, twice)
    int resolve();
    void Render();
    virtual ostream& toString(ostream& out) const;
    virtual const string getDisplayName() const;
    StackAbility(GameObserver* observer, int id, MTGAbility * _ability);
};

class PutInGraveyard: public Interruptible {
public:
    MTGCardInstance * card;
    int removeFromGame;
    int resolve();
    void Render();
    virtual ostream& toString(ostream& out) const;
    PutInGraveyard(GameObserver* observer, int id, MTGCardInstance * _card);
};


class DrawAction: public Interruptible
{
public:
    int nbcards;
    Player * player;
    int resolve();
    void Render();
    virtual ostream& toString(ostream& out) const;
    DrawAction(GameObserver* observer, int id, Player *  _player, int _nbcards);
};

class ATutorialMessage;
class LifeAction: public Interruptible
{
public:
    int amount;
    Damageable * target;
    int resolve();
    void Render();
    virtual ostream& toString(ostream& out) const;
    LifeAction(GameObserver* observer, int id, Damageable * _target, int amount);
};

class ActionStack :public GuiLayer
{
public:
    enum ActionStackMode{
        ACTIONSTACK_STANDARD = 0,
        ACTIONSTACK_TARGET = 1
    };

    typedef enum
    {
        NOT_DECIDED = 0,
        INTERRUPT = -1,
        DONT_INTERRUPT = 1,
        DONT_INTERRUPT_ALL = 2
    } InterruptDecision;

    typedef enum
    {
        PUT_IN_GRAVEARD,
        PUT_IN_HAND,
        PUT_IN_LIBRARY_TOP,
        PUT_IN_EXILE,
        PUT_IN_LIBRARY_BOTTOM,
        PUT_IN_LIBRARY_SECOND,
        PUT_IN_EXILE_IMPRINT
    } FizzleMode;

protected:
    InterruptDecision interruptDecision[2];
    float timer;
    int currentState;
    ActionStackMode mode;
    int checked;
    ATutorialMessage* currentTutorial;
    int interruptBtnXOffset, noBtnXOffset, noToAllBtnXOffset, interruptDialogWidth;
    int mUnasked; //a card of the opponent that nobody was asked about: it is shown for a moment
    float mUnaskedTime;
    float mPanelX, mPanelY;
    vector<Interruptible *> mRows; //what is listed in the panel, the newest first
    int mFirstRow; //of those that have room
    bool mIsOpen; //all of them are seen, and not only the name of the newest
    enum { kMostRows = 5 };

    bool isAskedHere();
    bool isOnOwnHand();
    void showUnasked(MTGCardInstance * card);
    void renderUnasked();
    void renderChoices(float y, bool withCard);
    void renderPanel(const string& title, JButton button, const string& hint, float height);
    void renderRows(Interruptible * chosen);
    float rowY(int row) const;
    CardSelector * selector();
    JButton handleInterruptRequest( JButton inputKey, int& x, int& y );

public:
    static const float kPanelWidth;

    void listWaiting(vector<PlayGuiObject*>& waiting); //the spells and abilities somebody is asked about
    void arrange(); //where they are on the screen
    bool isChoosing() const { return mode == ACTIONSTACK_TARGET && modal; } //a spell on the stack is chosen as the target
    float panelRight(); //the right edge of the panel with the question, 0 without one
    void readOn(); //the player still reads: the time to answer starts again

    Player * lastActionController;
    int setIsInterrupting(Player * player, bool log = true);
    int count( int type = 0 , int state = 0 , int display = -1);
    Interruptible * getActionElementFromCard(MTGCardInstance * card);
    Interruptible * getWaitingAbilityOf(MTGCardInstance * card); //the latest one
    Interruptible * getPrevious(Interruptible * next, int type = 0, int state = 0 , int display = -1);
    int getPreviousIndex(Interruptible * next, int type = 0, int state = 0 , int display = -1);
    Interruptible * getNext(Interruptible * previous, int type = 0, int state = 0 , int display = -1);
    int getNextIndex(Interruptible * previous, int type = 0, int state = 0 , int display = -1);
    void Fizzle(Interruptible * action, MTGCardInstance* fizzler = NULL, FizzleMode fizzleMode = PUT_IN_GRAVEARD);
    Interruptible * getAt(int id);
    void cancelInterruptOffer(InterruptDecision cancelMode = DONT_INTERRUPT, bool log = true);
    void endOfInterruption(bool log = true);
    void endOfQuestion(Player * player);
    Interruptible * getLatest(int state);
    Player * askIfWishesToInterrupt;
    int garbageCollect();
    //Two permanents can set each other off for ever (Sanguine Bond and Exquisite Blood, when the opponent can't lose): the duel stood
    //still and the stack grew until there was no memory. After this many abilities in one phase, no more are triggered in it.
    enum { MOST_IN_PHASE = 400 };
    int abilitiesInPhase;
    int addAction(Interruptible * interruptible);
    Spell * addSpell(MTGCardInstance* card, TargetChooser * tc, ManaCost * mana, int payResult, int storm, bool forcedinterrupt = false);
    int AddNextGamePhase();
    int AddNextCombatStep();
    int addPutInGraveyard(MTGCardInstance * card);
    int addDraw(Player * player, int nbcards = 1);
    int addLife(Damageable * _target,int amount = 0);
    int addDamage(MTGCardInstance * _source, Damageable * target, int _damage);
    int addAbility(MTGAbility * ability);
    void Update(float dt);
    bool CheckUserInput(JButton key);
    virtual void Render();
    ActionStack(GameObserver* game);
    int resolve();
    int has(Interruptible * action);
    int has(MTGAbility * ability);
    void addToAmount(MTGCardInstance * source, int more); //"is dealt damage" by several at once triggers once, with the sum
    void activePlayerFirst(size_t from); //what came on the stack at the same time: the active player's first, so that it is done last
    bool onlyPlayersActions(); //only spells, abilities and the end of a phase wait: no damage that is just being dealt
    int receiveEventPlus(WEvent * event);
#if defined (WIN32) || defined (LINUX) || defined (IOS)
    void Dump();
#endif
    void setCurrentTutorial(ATutorialMessage* message) {currentTutorial = message;};
    ATutorialMessage* getCurrentTutorial() {return currentTutorial;};
    bool isCalm() {return interruptDecision[0] == NOT_DECIDED && interruptDecision[1] == NOT_DECIDED;};
};

#endif
