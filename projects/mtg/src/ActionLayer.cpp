#include "PrecompiledHeader.h"

#include "ActionLayer.h"
#include "ActionStack.h"
#include "ExtraCost.h"
#include "GameObserver.h"
#include "Targetable.h"
#include "WEvent.h"
#include "AllAbilities.h"
#include "MTGRules.h"

#include <algorithm>

MTGAbility* ActionLayer::getAbility(int type)
{
    for (size_t i = 1; i < mObjects.size(); i++)
    {
        MTGAbility * a = ((MTGAbility *) mObjects[i]);
        if (a->aType == type)
        {
            return a;
        }
    }
    return NULL;
}

int ActionLayer::removeFromGame(ActionElement * e)
{
    mReactions.erase(e);
    int i = getIndexOf(e);
    if (i == -1)
        return 0;

    if (isWaitingForAnswer() == e)
        setCurrentWaitingAction(NULL);
    assert(e);
    e->destroy();

    i = getIndexOf(e); //the destroy event might have changed the contents of mObjects, so we get the index again
    if (i == -1)
        return 0; //Should not happen, it means we deleted thesame object twice?
    //always, not only when it still is an ability for mana: destroy() may have taken away the part that made it one, and then
    //the list of mana abilities kept it after it was deleted
    for (size_t m = manaObjects.size(); m-- > 0;)
        if (manaObjects[m] == e)
            manaObjects.erase(manaObjects.begin() + m);
    mObjects.erase(mObjects.begin() + i);
    return 1;
}

bool ActionLayer::moveToGarbage(ActionElement * e)
{
    if (removeFromGame(e))
    {
        garbage.push_back(e);
        return true;
    }
    //it may be put away in an ability that took everything from its card. There it would come back when nobody knows it any more:
    //Blood Moon on a card with Song of the Dryads gave it one more each time, until the game stood still
    for (size_t i = 1; i < mObjects.size() + takers.size(); ++i)
    {
        ALoseAbilities * taker = i < mObjects.size() ? dynamic_cast<ALoseAbilities *>(static_cast<MTGAbility *>(mObjects[i])) : takers[i - mObjects.size()];
        if (!taker)
            continue;
        vector<MTGAbility *>& stored = taker->storedAbilities;
        vector<MTGAbility *>::iterator it = std::find(stored.begin(), stored.end(), e);
        if (it == stored.end())
            continue;
        stored.erase(it);
        garbage.push_back(e);
        return true;
    }
    return false;

}

void ActionLayer::cleanGarbage(bool all)
{
    //what waits on the stack is still needed, also when the card that gave it has lost it in the meantime
    vector<ActionElement *> waiting;
    if (!all)
    {
        ActionStack * stack = observer->mLayers->stackLayer();
        for (size_t i = 0; i < stack->mObjects.size(); ++i)
        {
            Interruptible * action = static_cast<Interruptible *>(stack->mObjects[i]);
            if (action->type != ACTION_ABILITY || action->state != NOT_RESOLVED)
                continue;
            ActionElement * ability = static_cast<StackAbility *>(action)->ability;
            vector<ActionElement *>::iterator end = std::remove(garbage.begin(), garbage.end(), ability);
            if (end == garbage.end())
                continue;
            garbage.erase(end, garbage.end());
            if (std::find(waiting.begin(), waiting.end(), ability) == waiting.end())
                waiting.push_back(ability);
        }
    }
    if (garbage.size())
    {
        //an ability that gave out others keeps a list of them, and used to touch it again after they were gone
        const std::set<ActionElement *> gone(garbage.begin(), garbage.end());
        for (size_t i = 0; i < menuAbilities.size(); ++i)
            if (gone.count(menuAbilities[i]))
                menuAbilities[i] = NULL;
        for (size_t i = 0; i < mObjects.size(); ++i)
            if (mObjects[i])
                static_cast<ActionElement *>(mObjects[i])->forget(gone);
        for (size_t i = 0; i < waiting.size(); ++i) //these are in neither list
            waiting[i]->forget(gone);
        for (size_t p = 0; p < observer->players.size(); ++p)
        {
            MTGPlayerCards * cards = observer->players[p]->game;
            MTGGameZone * zones[] = { cards->inPlay, cards->graveyard, cards->hand, cards->library, cards->stack, cards->exile, cards->commandzone,
                cards->sideboard, cards->reveal, cards->temp, cards->garbage };
            for (int z = 0; z < 11; ++z)
                for (size_t i = 0; i < zones[z]->cards.size(); ++i)
                {
                    vector<MTGAbility *>& own = zones[z]->cards[i]->cardsAbilities;
                    for (size_t j = own.size(); j-- > 0;)
                        if (gone.count(own[j]))
                            own.erase(own.begin() + j);
                }
        }
    }
    //an ability can be here twice (thrown away, given back by an ability that loses its hold on it, thrown away again): delete it once
    std::set<ActionElement *> left(garbage.begin(), garbage.end());
    for (size_t i = mObjects.size(); i-- > 0;)
        if (mObjects[i] && left.count(static_cast<ActionElement *>(mObjects[i])))
            mObjects.erase(mObjects.begin() + i);
    for (size_t i = 0; i < garbage.size(); ++i)
    {
        if (left.erase(garbage[i]))
            SAFE_DELETE(garbage[i]);
    }
    garbage = waiting;
}

void ActionLayer::refreshAbilityCosts()
{
    vector<AAbilityCost *> changers;
    for (size_t i = 1; i < mObjects.size(); ++i)
        if (static_cast<MTGAbility *>(mObjects[i])->aType == MTGAbility::ABILITY_COST)
            if (AAbilityCost * changer = dynamic_cast<AAbilityCost *>(mObjects[i]))
                changers.push_back(changer);
    if (changers.empty() && !costsChanged)
        return;
    costsChanged = false;
    for (size_t i = 1; i < mObjects.size(); ++i)
    {
        ActivatedAbility * ability = dynamic_cast<ActivatedAbility *>(mObjects[i]);
        if (!ability || !ability->getCost())
            continue;
        int change = 0;
        for (size_t j = 0; j < changers.size(); ++j)
            change += changers[j]->changeFor(ability);
        ability->changeCost(change);
        if (ability->costChange)
            costsChanged = true;
    }
}

int ActionLayer::reactToClick(ActionElement * ability, MTGCardInstance * card)
{
    int result = ability?ability->reactToClick(card):0;
    if (result)
        stuffHappened = 1;
    return result;
}

int ActionLayer::reactToTargetClick(ActionElement* ability, Targetable * card)
{
    int result = ability->reactToTargetClick(card);
    if (result)
        stuffHappened = 1;
    return result;
}

//The player does not want to pay an extra cost after all
void ActionLayer::cancelPayment()
{
    if (!observer->mExtraPayment)
        return;
    const ExtraCosts * cancelled = observer->mExtraPayment;
    for (size_t i = 0; i < mObjects.size(); i++)
    {
        if (observer->mExtraPayment != cancelled)
            return; //what happens instead has ended it, or asks for something itself
        if (mObjects[i] != NULL)
        {
            ActionElement * currentAction = (ActionElement *) mObjects[i];
            currentAction->CheckUserInput(JGE_BTN_SEC);
            //check first with a mock up to see if any abilities will care about the extra payment
            //being cancelled. currently only menuability and paidability will care.
        }
    }
    if (observer->mExtraPayment != cancelled)
        return;
    observer->mExtraPayment->forget();
    observer->mExtraPayment = NULL;
}

//The friend used a button in the window of revealed cards
void ActionLayer::useRevealButton(JButton key)
{
    if (!observer->OpenedDisplay)
        return;
    for (size_t i = 0; i < mObjects.size(); i++)
    {
        MTGRevealingCards * reveal = dynamic_cast<MTGRevealingCards*>((ActionElement *) mObjects[i]);
        MTGScryCards * scry = dynamic_cast<MTGScryCards*>((ActionElement *) mObjects[i]);
        if ((reveal && reveal->revealDisplay == observer->OpenedDisplay) || (scry && scry->revealDisplay == observer->OpenedDisplay))
        {
            mRevealButton = key;
            Update(0);
            mRevealButton = JGE_BTN_NONE;
            return;
        }
    }
}
JButton ActionLayer::takeRevealButton(CardDisplay * window)
{
    const JButton key = mRevealButton;
    if (!window || window != observer->OpenedDisplay)
        return JGE_BTN_NONE;
    mRevealButton = JGE_BTN_NONE;
    return key;
}

Player * ActionLayer::windowOwner() const
{
    if (observer->OpenedDisplay && !observer->guiOpenDisplay)
        for (size_t i = 0; i < mObjects.size(); i++)
        {
            MTGRevealingCards * reveal = dynamic_cast<MTGRevealingCards*>((ActionElement *) mObjects[i]);
            MTGScryCards * scry = dynamic_cast<MTGScryCards*>((ActionElement *) mObjects[i]);
            if ((reveal && reveal->revealDisplay == observer->OpenedDisplay) || (scry && scry->revealDisplay == observer->OpenedDisplay))
                return ((MTGAbility *) mObjects[i])->source->controller();
        }
    return NULL;
}

CardDisplay * ActionLayer::shownWindow() const
{
    if (observer->OpenedDisplay && !observer->guiOpenDisplay)
        for (size_t i = 0; i < mObjects.size(); i++)
        {
            MTGRevealingCards * reveal = dynamic_cast<MTGRevealingCards*>((ActionElement *) mObjects[i]);
            MTGScryCards * scry = dynamic_cast<MTGScryCards*>((ActionElement *) mObjects[i]);
            if ((reveal && reveal->revealDisplay == observer->OpenedDisplay)
                || (scry && scry->revealDisplay == observer->OpenedDisplay && (!observer->isOnline() || scry->source->controller() == observer->localPlayer())))
                return observer->OpenedDisplay;
        }
    return NULL;
}

bool ActionLayer::holdKey(JButton key)
{
    if (mPlayingPending)
    {
        mPlayingPending = false;
        return false;
    }
    if (mPendingKey == JGE_BTN_NONE)
        mPendingKey = key;
    return true;
}

void ActionLayer::playPending()
{
    const int choice = mPendingChoice;
    const JButton key = mPendingKey;
    mPendingChoice = -1;
    mPendingKey = JGE_BTN_NONE;
    if (!observer->onlineMayActNow())
        return; //a move of the friend came first
    if (choice >= 0 && menuObject && abilitiesMenu && choice < (int) abilitiesMenu->mObjects.size() && isMyMenu())
    {
        mPlayingPending = true;
        if (abilitiesMenu->isMultipleChoice)
        {
            mPlayingPending = false;
            stringstream stream;
            stream << "choice " << choice;
            observer->logAction(observer->currentActionPlayer, stream.str());
            ButtonPressedOnMultipleChoice(choice);
        }
        else
            ButtonPressed(0, abilitiesMenu->mObjects[choice]->GetId());
        mPlayingPending = false;
    }
    else if (key != JGE_BTN_NONE && observer->OpenedDisplay && !menuObject)
        for (size_t i = 0; i < mObjects.size(); i++)
        {
            MTGRevealingCards * reveal = dynamic_cast<MTGRevealingCards*>((ActionElement *) mObjects[i]);
            MTGScryCards * scry = dynamic_cast<MTGScryCards*>((ActionElement *) mObjects[i]);
            if ((reveal && reveal->revealDisplay == observer->OpenedDisplay) || (scry && scry->revealDisplay == observer->OpenedDisplay))
            {
                mPlayingPending = true;
                ((ActionElement *) mObjects[i])->CheckUserInput(key);
                mPlayingPending = false;
                break;
            }
        }
}

bool ActionLayer::CheckUserInput(JButton key)
{
    if (observer->mExtraPayment && key == JGE_BTN_SEC)
    {
        if (observer->isOnline())
            observer->logAction(observer->currentlyActing(), "unpay"); //or the friend's copy of the duel waits for it for ever
        cancelPayment();
        return 1;
    }
    if (menuObject)
    {
        return false;
    }
    for (size_t i = 0; i < mObjects.size(); i++)
    {
        if (mObjects[i] != NULL)
        {
            ActionElement * currentAction = (ActionElement *) mObjects[i];
            if (currentAction->CheckUserInput(key))
                return true;
        }
    }
    return false;
}

void ActionLayer::Update(float dt)
{
    stuffHappened = 0;
    if (menuObject)
    {
        //against a friend the menu is open on both machines, and only the player who chooses may use its buttons:
        //when the other one could too, the two copies of the duel went different ways
        if (observer->isOnline())
            abilitiesMenu->listen(isMyMenu() && observer->onlineMayActNow() ? observer->getInput() : NULL);
        abilitiesMenu->Update(dt);
        return;
    }
    modal = 0;
    for (int i = (int)(mObjects.size()) - 1; i >= 0; i--)
    {
        //a dirty hack, there might be cases when the mObject array gets reshaped if an ability removes some of its children abilites
        if ((int) mObjects.size() <= i)
        {
            i = (int) (mObjects.size()) - 1;
            if (i<0)
                break;
        }

        if (mObjects[i] != NULL)
        {
            ActionElement * currentAction = (ActionElement *) mObjects[i];
            if (currentAction->testDestroy())
                observer->removeObserver(currentAction);
        }
    }
    GamePhase newPhase = observer->getCurrentGamePhase();
    ActionStack * stack = observer->mLayers->stackLayer();
    const size_t waiting = stack->mObjects.size();
    for (size_t i = 0; i < mObjects.size(); i++)
    {
        if (mObjects[i] != NULL)
        {
            ActionElement * currentAction = (ActionElement *) mObjects[i];
            currentAction->newPhase = newPhase;
            currentAction->Update(dt);
            currentAction->currentPhase = newPhase;
        }
    }
    stack->activePlayerFirst(waiting);

    if (cantCancel)
    {
        ActionElement * ae = isWaitingForAnswer();
        if(ae && ae->getActionTc())
        {
            if (!ae->getActionTc()->validTargetsExist())
            {
                cantCancel = 0;
                cancelCurrentAction();
                return;
            }
            int countTargets = ae->getActionTc()->countValidTargets();
            int maxTargets = ae->getActionTc()->maxtargets;
            if (countTargets < maxTargets)
            {
                /*
                @movedto(this|mygraveyard) from(mybattlefield):moveto(mybattlefield) 
                target(<2>creature[elf]|opponentgraveyard)
                and there were 3 in the grave, you have the valid amount needed, this function should not trigger
                ...however if you had only 1 in the grave, then the max targets is reset to the maximum you CAN
                use this effect on...in line with "up to" wording found on the cards with such abilities.
                without this, the game locks into a freeze state while you try to select the targets and dont have enough to
                fill the maxtargets list.
                */
                if (int(ae->getActionTc()->getNbTargets()) == countTargets && !ae->getActionTc()->autoChoice)//if the amount of targets is equal the all we can target
                {
                    ae->getActionTc()->done = true;//were done
                    ae->getActionTc()->source->getObserver()->cardClick(ae->getActionTc()->source, 0, false);//click source.
                }
            }
        }
    }
}

bool ActionLayer::isMyMenu()
{
    return !observer->isOnline() || observer->currentlyActing() == observer->localPlayer();
}

void ActionLayer::Render()
{
    if (menuObject && isMyMenu())
    {
        abilitiesMenu->Render();
        return;
    }

    for (size_t i = 0; i < mObjects.size(); i++)
    {
        if (mObjects[i] != NULL)
        {
            ActionElement * currentAction = (ActionElement *) mObjects[i];
            currentAction->Render();
        }
    }
}

void ActionLayer::setCurrentWaitingAction(ActionElement * ae)
{
    assert(!ae || !isWaitingForAnswer()); //one choice at a time: see TargetAbility::reactToClick and AIAction::Act
    currentWaitingAction = ae;
    if (!ae)
        cantCancel = 0;
}

TargetChooser * ActionLayer::getCurrentTargetChooser()
{
    if (currentWaitingAction && currentWaitingAction->waitingForAnswer)
        return currentWaitingAction->getActionTc();
    return NULL;
}

int ActionLayer::cancelCurrentAction()
{
    ActionElement * ae = isWaitingForAnswer();
    if (!ae)
        return 0;
    if (cantCancel && ae->getActionTc()->validTargetsExist())
        return 0;
    ae->waitingForAnswer = 0; //TODO MOVE THIS IN ActionElement
    setCurrentWaitingAction(NULL);
    return 1;
}

bool ActionLayer::castsWithoutPaying(MTGCardInstance * card)
{
    for (size_t i = 0; i < mObjects.size(); i++)
    {
        AACastCard * cast = dynamic_cast<AACastCard *>(static_cast<ActionElement *>(mObjects[i]));
        if (cast && !cast->processed && card == (cast->theNamedCard ? static_cast<Targetable *>(cast->theNamedCard) : cast->target))
            return true;
    }
    return false;
}

ActionElement * ActionLayer::isWaitingForAnswer()
{
    if (currentWaitingAction && currentWaitingAction->waitingForAnswer)
        return currentWaitingAction;
    return NULL;
}

int ActionLayer::stillInUse(MTGCardInstance * card)
{
    for (size_t i = 0; i < mObjects.size(); i++)
    {
        ActionElement * currentAction = (ActionElement *) mObjects[i];
        if (currentAction->stillInUse(card))
            return 1;
    }
    return 0;
}

int ActionLayer::multiplier(WEvent * event)
{
    int result = 1;
    for (size_t i = 0; i < mObjects.size(); i++)
    {
        GenericTriggeredAbility * ability = dynamic_cast<GenericTriggeredAbility *>(mObjects[i]);
        Trigger * instead = ability ? dynamic_cast<Trigger *>(ability->t) : NULL;
        if (instead && instead->multiplies > 1 && !instead->source->isPhased && instead->triggerOnEventImpl(event) && instead->mayTrigger())
            result *= instead->multiplies;
    }
    return result;
}

int ActionLayer::receiveEventPlus(WEvent * event)
{
    int result = 0;
    //What comes to be in answer to a card that moves does not hear of it, except what that card itself can do now (Rancor in the graveyard):
    //a copy with the same trigger made a copy of its own, which did the same, and so on for ever (Tomb of Horrors Adventurer)
    WEventZoneChange * moves = dynamic_cast<WEventZoneChange*>(event);
    const size_t before = mObjects.size();
    ActionStack * stack = observer->mLayers ? observer->mLayers->stackLayer() : NULL;
    const size_t waiting = stack ? stack->mObjects.size() : 0;
    for (size_t i = 0; i < mObjects.size(); i++)
    {
        ActionElement * currentAction = (ActionElement *) mObjects[i];
        if (moves && i >= before)
        {
            MTGAbility * added = dynamic_cast<MTGAbility*>(currentAction);
            if (added && added->source != moves->card)
                continue;
        }
        result += currentAction->receiveEvent(event);
    }
    if (stack)
        stack->activePlayerFirst(waiting);
    return result;
}

int ActionLayer::isReactingToTargetClick(Targetable * card)
{
    int result = 0;

    if (isWaitingForAnswer())
        return -1;

    for (size_t i = 0; i < mObjects.size(); i++)
    {
        ActionElement * currentAction = (ActionElement *) mObjects[i];
        result += currentAction->isReactingToTargetClick(card);
    }
    return result;
}

int ActionLayer::reactToTargetClick(Targetable * card)
{
    int result = 0;

    ActionElement * ae = isWaitingForAnswer();
    if (ae)
        return reactToTargetClick(ae, card);

    for (size_t i = 0; i < mObjects.size(); i++)
    {
        ActionElement * currentAction = (ActionElement *) mObjects[i];
        result += currentAction->reactToTargetClick(card);
    }
    return result;
}

bool ActionLayer::getMenuIdFromCardAbility(MTGCardInstance *card, MTGAbility *ability, int& menuId)
{
    int ctr = 0;
    for (size_t i = 0; i < mObjects.size(); i++)
    {
        ActionElement * currentAction = (ActionElement *) mObjects[i];
        if (currentAction->isReactingToClick(card))
        {
            if(currentAction == ability) {
                // code corresponding to that is in setMenuObject
                menuId = ctr;
                ctr++;
            }
        }
    }

    if(ctr == 0 || ctr == 1)
    {
        return false;
    }
    else
        return true;
}

//TODO Simplify with only object !!!
int ActionLayer::isReactingToClick(MTGCardInstance * card)
{
    int result = 0;

    if (isWaitingForAnswer())
        return -1;

    mReactions.clear(); //what is left of a click that opened a menu
    for (size_t i = 0; i < mObjects.size(); i++)
    {
        ActionElement * currentAction = (ActionElement *) mObjects[i];
        if (currentAction->isReactingToClick(card))
        {
            ++result;
            mReactions.insert(currentAction);
        }
    }

    return result;
}

int ActionLayer::reactToClick(MTGCardInstance * card)
{
    int result = 0;

    ActionElement * ae = isWaitingForAnswer();
    if (ae)
        return reactToClick(ae, card);

    std::set<ActionElement*>::const_iterator iter = mReactions.begin();
    std::set<ActionElement*>::const_iterator end = mReactions.end();
    for (; iter !=end; ++iter)
    {
        result += reactToClick(*iter, card);
        if (result)
            break;
    }

#ifdef WIN32
    // if we hit this, then something strange has happened with the click logic - reactToClick()
    // should never be called if isReactingToClick() previously didn't have an object return true
    assert(!mReactions.empty());
#endif

    mReactions.clear();
    return result;
}

bool ActionLayer::lordGives(MTGCardInstance * card, int keyword)
{
    for (size_t i = 0; i < mObjects.size(); ++i)
    {
        ALord * lord = dynamic_cast<ALord *>((ActionElement *) mObjects[i]);
        if (!lord || lord->oneShot || !lord->source || lord->source->isPhased)
            continue;
        bool gives = false;
        if (keyword >= 0)
        {
            ABasicAbilityModifier * modifier = dynamic_cast<ABasicAbilityModifier *>(lord->ability);
            gives = modifier && modifier->ability == keyword && modifier->modifier > 0;
        }
        else
        {
            ATransformer * change = dynamic_cast<ATransformer *>(lord->ability);
            gives = dynamic_cast<ALoseAbilities *>(lord->ability) != NULL
                || (change && std::find(change->newAbilitiesList.begin(), change->newAbilitiesList.end(), string("loseabilities")) != change->newAbilitiesList.end());
        }
        if (gives && lord->canBeInList(card))
            return true;
    }
    return false;
}

void ActionLayer::setMenuObject(Targetable * object, bool must, MayAbility * asking)
{
    if (!object)
    {
        DebugTrace("FATAL: ActionLayer::setMenuObject");
        return;
    }
    menuObject = object;

    SAFE_DELETE(abilitiesMenu);
    abilitiesTriggered = NULL;
    menuAbilities.clear();
    vector<ActionElement *> triggeredAbilities;

    abilitiesMenu = NEW SimpleMenu(observer->getInput(), observer->getResourceManager(), 10, this, Fonts::MAIN_FONT, 100, 100, object->getDisplayName().c_str());
    abilitiesTriggered = NEW SimpleMenu(observer->getInput(), observer->getResourceManager(), 10, this, Fonts::MAIN_FONT, 100, 100, object->getDisplayName().c_str());
    currentActionCard = (MTGCardInstance*)object;
    for (size_t i = 0; i < mObjects.size(); i++)
    {
        ActionElement * currentAction = (ActionElement *) mObjects[i];
        MayAbility * other = currentAction == asking ? NULL : dynamic_cast<MayAbility *>(currentAction);
        if (other && other->fromTrigger && (!other->triggered || (asking && other->fromTrigger == asking->fromTrigger)))
            continue; //the same trigger came twice: one question after the other
        if (currentAction->isReactingToTargetClick(object))
        {
            if(dynamic_cast<MTGAbility*>(currentAction)->getCost()||dynamic_cast<PermanentAbility*>(currentAction))
            {
                abilitiesMenu->Add(i, currentAction->getMenuText());
                menuAbilities.push_back(currentAction);
            }
            else
            {
                //the only time this condiation is hit is when we are about to display a menu of abilities
                //which were triggered through a triggered ability or abilities such as multiple target(
                //and may abilities appearing on cards ie: auto=may draw:1
                //this prevents abilities activated otherwise from displaying on the same menu as "triggered" and
                //"put in play" abilities. an activated ability of a card should never share a menu with
                //a triggered or may ability as it leads to exploits.
                //only exception is perminent abilities such as "cast card normally" which can share the menu with autohand=
                abilitiesTriggered->Add(i, currentAction->getMenuText());
                triggeredAbilities.push_back(currentAction);
            }
        }
    }
    if(abilitiesTriggered->mCount)
    {
        SAFE_DELETE(abilitiesMenu);
        abilitiesMenu = abilitiesTriggered;
        menuAbilities = triggeredAbilities;
    }
    else
    {
        SAFE_DELETE(abilitiesTriggered);
    }
    if (!must)
        abilitiesMenu->Add(kCancelMenuID, "Cancel");
    else
        cantCancel = 1;
    modal = 1;
}

void ActionLayer::setCustomMenuObject(Targetable * object, bool must,vector<MTGAbility*>abilities,string customName)
{
    if (!object)
    {
        DebugTrace("FATAL: ActionLayer::setCustomMenuObject");
        return;
    }
    menuObject = object;
    SAFE_DELETE(abilitiesMenu);
    menuAbilities.clear();
    abilitiesMenu = NEW SimpleMenu(observer->getInput(), observer->getResourceManager(), 10, this, Fonts::MAIN_FONT, 100, 100, customName.size()?customName.c_str():object->getDisplayName().c_str());
    currentActionCard = NULL;
    abilitiesMenu->isMultipleChoice = false;
    if(abilities.size())
    {
        abilitiesMenu->isMultipleChoice = true;
        for(int w = 0; w < int(abilities.size());w++)
        {
            ActionElement* currentAction = (ActionElement*)abilities[w];
            currentActionCard = (MTGCardInstance*)abilities[0]->target;
            abilitiesMenu->Add(mObjects.size()-1, currentAction->getMenuText(),"",false);
        }
    }
    if (!must)
        abilitiesMenu->Add(kCancelMenuID, "Cancel");
    else
        cantCancel = 1;
    modal = 1;
}

void ActionLayer::doReactTo(int menuIndex)
{

    if (menuObject && abilitiesMenu && menuIndex >= 0 && menuIndex < (int) abilitiesMenu->mObjects.size())
    {
        int controlid = abilitiesMenu->mObjects[menuIndex]->GetId();
        DebugTrace("ActionLayer::doReactTo " << controlid);
        if (abilitiesMenu && abilitiesMenu->isMultipleChoice)
        {
            return ButtonPressedOnMultipleChoice(menuIndex);
        }
        ButtonPressed(0, controlid);
    }
}

void ActionLayer::ButtonPressed(int, int controlid)
{
    stringstream stream;
    ActionElement * chosen = NULL;
    for(size_t i = 0; i < abilitiesMenu->mObjects.size(); i++)
    {   // this computes the reverse from the doReactTo method
        if(abilitiesMenu->mObjects[i]->GetId() == controlid)
        {
            if (observer->isOnline() && !observer->mApplyingRemote && !mPlayingPending)
            {
                mPendingChoice = (int) i;
                return;
            }
            mPlayingPending = false;
            chosen = menuAbility(i);
            stream << "choice " << i;
            observer->logAction(observer->currentActionPlayer, stream.str());
            break;
        }
    }

    if(this->abilitiesMenu && this->abilitiesMenu->isMultipleChoice)
    {
        return ButtonPressedOnMultipleChoice();
    }
    if (chosen && getIndexOf(chosen) != -1)
    {
        chosen->reactToTargetClick(menuObject);
        menuObject = 0;
        currentActionCard = NULL;
    }
    else if (controlid == kCancelMenuID || controlid >= 0) //or this ability is gone: it can't be used any more, and the menu must not stay
    {
        observer->mLayers->stackLayer()->endOfInterruption(false);
        menuObject = 0;
        currentActionCard = NULL;
    }
    else
    {
        // fallthrough case. We have an id we don't recognize - do nothing, don't clear the menu!
        //assert(false);
    }
}

void ActionLayer::ButtonPressedOnMultipleChoice(int choice)
{
    int currentMenuObject = -1;
    for(int i = int(mObjects.size()-1);i > 0;i--)
    {
        //the currently displayed menu is not always the currently listenning action object
        //find the menu which is displayed.
        MenuAbility * ma = dynamic_cast<MenuAbility *>(mObjects[i]);//find the active menu
        if(ma && ma->triggered)
        {
            currentMenuObject = i;
            break;
        }
    }
    if (currentMenuObject >= 0 && currentMenuObject < static_cast<int>(mObjects.size()))
    {
        ActionElement * currentAction = (ActionElement *) mObjects[currentMenuObject];
        currentAction->reactToChoiceClick(menuObject,choice > -1?choice:this->abilitiesMenu->getmCurr(),currentMenuObject);
        MenuAbility * ma = dynamic_cast<MenuAbility *>(mObjects[currentMenuObject]);
        if(ma)
            ma->removeMenu = true;//we clicked something, close menu now.
    }
    else if (currentMenuObject == kCancelMenuID)
    {
        observer->mLayers->stackLayer()->endOfInterruption(false);
    }
    menuObject = 0;
    currentActionCard = NULL;
}

ActionLayer::ActionLayer(GameObserver *observer)
    : GuiLayer(observer)
{
    costsChanged = false;
    menuObject = NULL;
    abilitiesMenu = NULL;
    abilitiesTriggered = NULL;
    stuffHappened = 0;
    mPendingChoice = -1;
    mPendingKey = JGE_BTN_NONE;
    mRevealButton = JGE_BTN_NONE;
    mPlayingPending = false;
    currentWaitingAction = NULL;
    cantCancel = 0;
}

ActionLayer::~ActionLayer()
{
    while(mObjects.size())
        moveToGarbage((ActionElement *) mObjects[mObjects.size() - 1]);
    SAFE_DELETE(abilitiesMenu);
    cleanGarbage(true);
}
