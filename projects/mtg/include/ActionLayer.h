/*
 *  Wagic, The Homebrew ?! is licensed under the BSD license
 *  See LICENSE in the Folder's root
 *  http://wololo.net/wagic/
 */

#ifndef _ACTIONLAYER_H_
#define _ACTIONLAYER_H_

#include "GuiLayers.h"
#include "ActionElement.h"
#include "SimpleMenu.h"
#include "MTGAbility.h"

#include <set>

class ALoseAbilities;
class CardDisplay;
class GuiLayer;
class Targetable;
class WEvent;
class CardDisplay;

class MayAbility;
class ActionLayer: public GuiLayer, public JGuiListener
{
public:
    vector<ActionElement *> garbage;
    Targetable * menuObject;
    SimpleMenu * abilitiesMenu;
    SimpleMenu * abilitiesTriggered;
    //What the lines of the menu stand for. The number of a line is the place its ability had in mObjects as the menu opened:
    //when others leave while the menu is open, that place belongs to another one or to nobody
    vector<ActionElement *> menuAbilities;
    ActionElement * menuAbility(size_t line) const { return line < menuAbilities.size() ? menuAbilities[line] : NULL; }; //NULL: "Cancel", or gone
    MTGCardInstance * currentActionCard;
    int stuffHappened;
    int mPendingChoice; //-1: none
    JButton mPendingKey;
    bool mPlayingPending;
    virtual void Render();
    virtual void Update(float dt);
    bool CheckUserInput(JButton key);
    ActionLayer(GameObserver *observer);
    ~ActionLayer();
    int cancelCurrentAction();
    ActionElement * isWaitingForAnswer();
    int isReactingToTargetClick(Targetable * card);
    int receiveEventPlus(WEvent * event);
    int multiplier(WEvent * event); //of the damage or life that is about to be dealt or gained
    int reactToTargetClick(Targetable * card);
    int isReactingToClick(MTGCardInstance * card);
    bool getMenuIdFromCardAbility(MTGCardInstance *card, MTGAbility *ability, int& menuId);
    int reactToClick(MTGCardInstance * card);
    int reactToClick(ActionElement * ability, MTGCardInstance * card);
    int reactToTargetClick(ActionElement * ability, Targetable * card);
    int stillInUse(MTGCardInstance * card);
    void setMenuObject(Targetable * object, bool must = false, MayAbility * asking = NULL);
    bool lordGives(MTGCardInstance * card, int keyword); //or takes all abilities away (keyword -1): it applies to this card as it enters
    void setCustomMenuObject(Targetable * object, bool must = false,vector<MTGAbility*>abilities = vector<MTGAbility*>(),string customName = "");
    void ButtonPressed(int controllerid, int controlid);
    void ButtonPressedOnMultipleChoice(int choice = -1);
    void doReactTo(int menuIndex);
    void cancelPayment();
    //Against a friend: a button for the window of revealed cards. On both machines the window uses it in its own Update, as it does without
    //a friend: a second choice without a target is made and done there. Made outside, it was removed before it was done.
    void useRevealButton(JButton key);
    JButton takeRevealButton(CardDisplay * window);
    JButton mRevealButton;
    //Against a friend what is pressed in a menu or in a window of revealed cards is played as the next frame starts:
    //there the friend's machine plays it too. In the middle of an update things would happen in another order here.
    void playPending();
    Player * windowOwner() const; //the player who chooses in the window of revealed cards that is open, or NULL
    CardDisplay * shownWindow() const; //the window of revealed cards, if this player sees it
    bool holdKey(JButton key); //true: kept for the next frame
    bool isMyMenu(); //against a friend: the one who is asked sits here
    TargetChooser * getCurrentTargetChooser();
    void setCurrentWaitingAction(ActionElement * ae);
    MTGAbility * getAbility(int type);
    bool castsWithoutPaying(MTGCardInstance * card); //"activate castcard(..)" waits for the targets of this card
    int checkCantCancel(){return cantCancel;};
    
    //Removes from game but does not move the element to garbage. The caller must take care of deleting the element.
    int removeFromGame(ActionElement * e);
    
    bool moveToGarbage(ActionElement * e);
    
    void cleanGarbage(bool all = false); //all: also what still waits on the stack
    bool costsChanged; //some ability costs more or less than its card says
    void refreshAbilityCosts();
    vector<ALoseAbilities *> takers; //these are taking all abilities away from their card right now

protected:
    ActionElement * currentWaitingAction;
    int cantCancel;
    std::set<ActionElement*> mReactions;
};

#endif
