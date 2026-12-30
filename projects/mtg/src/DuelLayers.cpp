#include "PrecompiledHeader.h"

#include "MTGRules.h"
#include "CardSelector.h"
#include "GuiCombat.h"
#include "Lesson.h"
#include "Coach.h"
#include "GuiBackground.h"
#include "GuiFrame.h"
#include "GuiPhaseBar.h"
#include "GuiAvatars.h"
#include "GuiHand.h"
#include "GuiImpact.h"
#include "GuiPlay.h"
#include "GuiMana.h"
#include "Trash.h"
#include "DuelLayers.h"
#include "GuiStatic.h"
#include "PanelLook.h"

namespace
{
    const float kSettle = 0.4f;
    const float kLongWait = 0.5f; //shorter ones are only the computer that does not want to answer
    const float kPassDelay = 0.5f; //time to see what was started, and to stop it

    JButton handButton()
    {
        return options[Options::REVERSETRIGGERS].number ? JGE_BTN_PREV : JGE_BTN_NEXT;
    }

    JButton phaseButton()
    {
        return options[Options::REVERSETRIGGERS].number ? JGE_BTN_NEXT : JGE_BTN_PREV;
    }

    bool isDirection(JButton key)
    {
        return key == JGE_BTN_LEFT || key == JGE_BTN_RIGHT || key == JGE_BTN_UP || key == JGE_BTN_DOWN;
    }

    bool acts(JButton key)
    {
        return key == JGE_BTN_OK || key == JGE_BTN_SEC || key == JGE_BTN_PRI || key == JGE_BTN_CTRL || key == phaseButton();
    }
}

CardSelectorBase* DuelLayers::getCardSelector()
{
    return mCardSelector;
}

void DuelLayers::CheckUserInput(int isAI)
{
    JButton key;
    int x, y;
    JGE* jge = observer->getInput();
    if(!jge) return;

    while ((key = jge->ReadButton()) || jge->GetLeftClickCoordinates(x, y))
    {
        if (isPassingTurn() && acts(key))
        {
            mPassedTurn = -1; //any of these buttons stops it, and does nothing else
            jge->LeftClickedProcessed();
            break;
        }
        if (isAI && !observer->isLoading())
        {
            mHasLooked = true;
            look(key);
        }
        else if (!isAI && !isSettled(key)) {}
        else if (!isAI && key == JGE_BTN_CTRL && mayPassTurn())
            passTurn();
        else if ((!isAI) && ((0 != key) ||  jge->GetLeftClickCoordinates(x, y)))
        {
            if (observer->lesson && observer->lesson->takes(key)) {
                jge->LeftClickedProcessed();
                break;
            }
            if (observer->coach && observer->coach->takes(key)) {
                jge->LeftClickedProcessed();
                break;
            }
            if (stack->CheckUserInput(key)) {
                jge->LeftClickedProcessed();
                break;
            }
            if (combat->CheckUserInput(key)) {
                jge->LeftClickedProcessed();
                break;
            }
            // Zone shortcuts also act on focus, so guard them before they see Circle.
            if (key == JGE_BTN_OK && mCardSelector->pointingAtSpace())
                break;
            if (avatars->CheckUserInput(key)) {
                jge->LeftClickedProcessed();
                break; //avatars need to check their input before action (CTRL_CROSS)
            }
            if (action->CheckUserInput(key)) {
                jge->LeftClickedProcessed();
                break;
            }
            if (hand->CheckUserInput(key)) {
                jge->LeftClickedProcessed();
                break;
            }
            if (mCardSelector->CheckUserInput(key)) {
                jge->LeftClickedProcessed();
                break;
            }
        }
        jge->LeftClickedProcessed();
    }
}

void DuelLayers::look(JButton key)
{
    if (stack->askIfWishesToInterrupt)
        stack->readOn();
    if (key == JGE_BTN_CANCEL)
    {
        mCardSelector->CheckUserInput(key);
        return;
    }
    if (GuiGameZone * pile = avatars->openPile())
    {
        if (key == JGE_BTN_LEFT || key == JGE_BTN_RIGHT)
            pile->cd->CheckUserInput(key);
        else if (key != JGE_BTN_NONE && key != JGE_BTN_OK && pile->type != GUI_LIBRARY) //a library is open to choose a card
            pile->toggleDisplay();
        return;
    }
    if (CardDisplay * window = action->shownWindow())
    {
        if (key == JGE_BTN_LEFT || key == JGE_BTN_RIGHT)
            window->CheckUserInput(key);
        return;
    }
    if (combat->isOpen())
        return;
    if (key == handButton())
        hand->CheckUserInput(key);
    else if (key == JGE_BTN_OK && !stack->askIfWishesToInterrupt && !mCardSelector->pointingAtSpace())
    {
        if (GuiGameZone * pile = dynamic_cast<GuiGameZone *>(mCardSelector->chosen()))
            pile->look();
    }
    else if (isDirection(key))
        mCardSelector->CheckUserInput(key);
    else
        mCardSelector->CheckUserInput(JGE_BTN_NONE); //a click only chooses
}

void DuelLayers::settle(bool isQuestion)
{
    static const JButton all[] = { JGE_BTN_OK, JGE_BTN_SEC, JGE_BTN_PRI, JGE_BTN_CTRL, JGE_BTN_PREV, JGE_BTN_NEXT, JGE_BTN_LEFT, JGE_BTN_RIGHT, JGE_BTN_UP, JGE_BTN_DOWN };
    JGE * jge = observer->getInput();
    mSettle = kSettle;
    mHeld = 0;
    for (size_t i = 0; jge && i < sizeof(all) / sizeof(*all); ++i)
        if ((isQuestion || acts(all[i])) && jge->GetButtonState(all[i]))
            mHeld |= 1u << all[i];
}

bool DuelLayers::isSettled(JButton key)
{
    if (mHeld & (1u << key))
        return false;
    return mSettle <= 0 || !(mQuestion || acts(key));
}

void DuelLayers::updateLooking(float dt, bool playerInput)
{
    JGE * jge = observer->getInput();
    if (mSettle > 0)
        mSettle -= dt;
    for (int i = 0; mHeld && jge && i < 32; ++i)
        if ((mHeld & (1u << i)) && !jge->GetButtonState((JButton) i))
            mHeld &= ~(1u << i);

    const Interruptible * question = stack->askIfWishesToInterrupt == getRenderedPlayer() ? stack->getLatest(NOT_RESOLVED) : NULL;
    const bool isNew = question && question != mQuestion;
    mQuestion = question;
    if (isNew || (playerInput && (mWaited > kLongWait || (mHasLooked && mWaited > 0))))
        settle(isNew);
    mWaited = playerInput ? 0 : mWaited + dt;
    if (playerInput)
        mHasLooked = false;
    if (playerInput || question)
        if (GuiGameZone * pile = avatars->openPile())
        {
            if (question && observer->guiOpenDisplay != pile)
                pile->toggleDisplay(); //what is asked is more important
            else if (!observer->isOpeningHandAsked())
                pile->lookIsOver();
        }

    vector<PlayGuiObject*> waiting;
    stack->listWaiting(waiting);
    mCardSelector->showStack(waiting, isNew);
    mCardSelector->Update(0); //where the large card is
    stack->arrange();
}

bool DuelLayers::mayPassTurn()
{
    return observer->currentPlayer == getRenderedPlayer() && observer->currentPlayer->isHuman() && !observer->lesson && !observer->isOpeningHandAsked()
        && !observer->playerChoosingMulliganCards() && !observer->didWin() && !needsPlayer();
}

void DuelLayers::passTurn()
{
    if (!mayPassTurn())
        return;
    mPassedTurn = observer->turn;
    mPassedPhase = observer->getCurrentGamePhase();
    mPassTime = mNoteTime = 0;
    mPassNote = "";
}

//Something only the player can do or decide
bool DuelLayers::needsPlayer()
{
    Player * me = getRenderedPlayer();
    if (stack->askIfWishesToInterrupt == me || observer->isInterrupting == me || action->menuObject || observer->getCurrentTargetChooser()
        || action->isWaitingForAnswer() || observer->mExtraPayment || observer->OpenedDisplay || combat->isOpen())
        return true;
    Interruptible * played = NULL;
    while ((played = stack->getNext(played, 0, NOT_RESOLVED)))
        if (played->card() && played->card()->controller() != me)
            return true; //the opponent has answered
    if (!isPassingTurn() || observer->getCurrentGamePhase() == mPassedPhase)
        return false;
    if (observer->getCurrentGamePhase() == MTG_PHASE_COMBATATTACKERS)
        for (int i = 0; i < me->game->inPlay->nb_cards; ++i)
        {
            MTGCardInstance * card = me->game->inPlay->cards[i];
            if (card->has(Constants::MUSTATTACK) && !card->isAttacker() && card->canAttack())
            {
                mPassNote = _("Has to attack: ") + _(card->getName());
                return true;
            }
        }
    const int most = std::max(0, me->handsize + me->handmodifier);
    if (observer->getCurrentGamePhase() != MTG_PHASE_CLEANUP || me->nomaxhandsize || me->game->hand->nb_cards <= most)
        return false;
    std::ostringstream cards;
    cards << me->game->hand->nb_cards - most;
    mPassNote = PanelLook::with(_("Too many cards in hand. Discard: %s"), cards.str());
    return true;
}

void DuelLayers::updatePassing(float dt, bool playerInput)
{
    if (mNoteTime > 0)
        mNoteTime -= dt;
    if (!isPassingTurn())
        return;
    if (observer->turn != mPassedTurn || observer->currentPlayer != getRenderedPlayer() || needsPlayer())
    {
        mPassedTurn = -1;
        mNoteTime = mPassNote.empty() ? 0 : 3.0f;
        return;
    }
    mPassTime += dt;
    if (playerInput && mPassTime >= kPassDelay && observer->currentlyActing() == getRenderedPlayer() && !stack->getNext(NULL, 0, NOT_RESOLVED))
        phaseHandler->NextGamePhase(); //as the button does
}

//The player wants to answer: what to do now, and how to get out of it
bool DuelLayers::renderResponding()
{
    Player * me = getRenderedPlayer();
    if (observer->isInterrupting != me || me->isAI() || stack->askIfWishesToInterrupt || !stack->getLatest(NOT_RESOLVED)
        || action->menuObject || observer->OpenedDisplay || combat->isOpen())
        return false;
    const char * what = observer->mExtraPayment ? "Choose how to pay" : observer->getCurrentTargetChooser() ? "Choose a target" : "Choose your response";
    JRenderer::GetInstance()->FillRoundRect(120, 21, 228, 10, 6, SCREEN_COLOR(226, 16, 15, 18));
    PanelLook::write(_(what), 134, 25, 1, PanelLook::gold(), JGETEXT_LEFT, 150);
    if (!action->checkCantCancel() || !observer->getCurrentTargetChooser()) //some choices have to be made
        SimpleMenu::RenderButtonHint(JGE_BTN_SEC, _("Back"), 290, 25);
    return true;
}

void DuelLayers::renderPassing()
{
    if (!isPassingTurn() && mNoteTime <= 0)
        return;
    const float y = observer->isOnline() ? 45.0f : 21.0f; //under what is said about the friend
    JRenderer::GetInstance()->FillRoundRect(120, y, 228, 10, 6, SCREEN_COLOR(226, 16, 15, 18));
    if (!isPassingTurn())
    {
        PanelLook::write(mPassNote, SCREEN_WIDTH_F / 2, y + 4, 1, PanelLook::gold(), JGETEXT_CENTER, 220);
        return;
    }
    PanelLook::write(_("Passing your turn"), 134, y + 4, 1, PanelLook::gold(), JGETEXT_LEFT, 130);
    SimpleMenu::RenderButtonHint(JGE_BTN_SEC, _("Stop"), 290, y + 4);
}

void DuelLayers::Update(float dt, Player * currentPlayer)
{
    for (int i = 0; i < nbitems; ++i)
        objects[i]->Update(dt);

    int isAI = currentPlayer->isAI() || currentPlayer != getObserver()->players[mPlayerViewIndex]; // Fix for 2 players hand.
    if (!getObserver()->onlineMayActNow())
        isAI = 1; //a move of the friend was just played: the buttons wait one frame
    if (isAI && !currentPlayer->getObserver()->isLoading() && !getObserver()->isOpeningHandAsked())
        currentPlayer->Act(dt);

    //while the player looks at the first hand (the computer waits), the buttons are the player's: to read cards, and to put one back
    const bool playerInput = !isAI || getObserver()->isOpeningHandAsked();
#ifdef PSP
    //the stick only looks, so it always works, unless something lies over the cards
    const bool boardInput = !observer->isLoading() && !avatars->openPile() && !action->shownWindow()
        && !stack->isChoosing() && !combat->isOpen() && !(action->menuObject && action->isMyMenu()) && !(mQuestion && mSettle > 0);
    mCardSelector->UpdatePointer(dt, boardInput);
    if (mCardSelector->isPointing() && mQuestion)
        stack->readOn();
#endif
    updateLooking(dt, playerInput);
    updatePassing(dt, playerInput);
    CheckUserInput(!playerInput);
}

ActionStack * DuelLayers::stackLayer()
{
    return stack;
}

GuiCombat * DuelLayers::combatLayer()
{
    return combat;
}

ActionLayer * DuelLayers::actionLayer()
{
    return action;
}

bool DuelLayers::isHandOpen() const
{
    return hand->isOpen();
}

GuiAvatars * DuelLayers::GetAvatars()
{
    return avatars;
}

DuelLayers::DuelLayers(GameObserver* go, int playerViewIndex) :
    nbitems(0), mPlayerViewIndex(playerViewIndex), mQuestion(NULL), mWaited(0), mHasLooked(false), mSettle(0), mHeld(0),
    mPassedTurn(-1), mPassedPhase(0), mPassTime(0), mNoteTime(0)
{
    observer = go;
    observer->mLayers = this;
    mCardSelector = NEW CardSelector(go, this);
    //1 Action Layer
    action = NEW ActionLayer(go);
    action->Add(phaseHandler = NEW MTGGamePhase(go, action->getMaxId())); //Phases handler
    action->Add(NEW OtherAbilitiesEventReceiver(go, -1)); //autohand, etc... handler
    //Other display elements
    action->Add(NEW HUDDisplay(go, -1));

    Add(NEW GuiMana(20, 20, getRenderedPlayerOpponent()));
    Add(NEW GuiMana(440, 20, getRenderedPlayer()));
    Add(stack = NEW ActionStack(go));
    Add(combat = NEW GuiCombat(go));
    Add(action);
    Add(NEW GuiImpact(this)); //drawn over the cards and the portraits, but under the menus
    Add(mCardSelector);
    Add(hand = NEW GuiHandSelf(go, getRenderedPlayer()->game->hand));
    Add(avatars = NEW GuiAvatars(this));
    Add(NEW GuiHandOpponent(go, getRenderedPlayerOpponent()->game->hand));
    Add(NEW GuiPlay(this));
    Add(NEW GuiPhaseBar(this));
    Add(NEW GuiFrame(go));
    Add(NEW GuiBackground(go));
}

DuelLayers::~DuelLayers()
{
    mCardSelector->showStack(vector<PlayGuiObject*>(), false);
    int _nbitems = nbitems;
    nbitems = 0;
    for (int i = 0; i < _nbitems; ++i)
    {
        if (objects[i] != mCardSelector)
        {
            SAFE_DELETE(objects[i]);
            objects[i] = NULL;
        }
    }

    for (size_t i = 0; i < waiters.size(); ++i)
        delete (waiters[i]);
    observer->mTrash->cleanup();

    SAFE_DELETE(mCardSelector);
}

void DuelLayers::Add(GuiLayer * layer)
{
    objects.push_back(layer);
    nbitems++;
}

void DuelLayers::Remove()
{
    --nbitems;
}

void DuelLayers::Render()
{
    bool focusMakesItThrough = true;
    for (int i = 0; i < nbitems; ++i)
    {
        objects[i]->hasFocus = focusMakesItThrough;
        if (objects[i]->modal)
            focusMakesItThrough = false;
    }
    for (int i = nbitems - 1; i >= 0; --i)
        objects[i]->Render();
    if (!renderResponding())
        renderPassing();
}

int DuelLayers::receiveEvent(WEvent * e)
{

#if 0
#define PRINT_IF(type) { type *foo = dynamic_cast<type*>(e); if (foo) cout << "Is a " #type " " << *foo << endl; }
    cout << "Received event " << e << " ";
    PRINT_IF(WEventZoneChange);
    PRINT_IF(WEventDamage);
    PRINT_IF(WEventPhaseChange);
    PRINT_IF(WEventCardUpdate);
    PRINT_IF(WEventCardTap);
    PRINT_IF(WEventCreatureAttacker);
    PRINT_IF(WEventCreatureBlocker);
    PRINT_IF(WEventCreatureBlockerRank);
    PRINT_IF(WEventCombatStepChange);
    PRINT_IF(WEventEngageMana);
    PRINT_IF(WEventConsumeMana);
    PRINT_IF(WEventEmptyManaPool);
#endif

    int used = 0;
    for (int i = 0; i < nbitems; ++i)
        used |= objects[i]->receiveEventPlus(e);
    if (!used)
    {
        Pos* p;
        if (WEventZoneChange *event = dynamic_cast<WEventZoneChange*>(e))
        {
            MTGCardInstance* card = event->card;
            if (card->view)
                waiters.push_back(p = NEW Pos(*(card->view)));
            else
                waiters.push_back(p = NEW Pos(0, 0, 0, 0, 255));
            const Pos* ref = card->view;
            while (card)
            {
                if (ref == card->view)
                    card->view = p;
                card = card->next;
            }
        }
    }
    for (int i = 0; i < nbitems; ++i)
        objects[i]->receiveEventMinus(e);

    if (WEventPhaseChange *event = dynamic_cast<WEventPhaseChange*>(e))
        if (MTG_PHASE_BEFORE_BEGIN == event->to->id)
            observer->mTrash->cleanup();

    return 1;
}

float DuelLayers::RightBoundary()
{
    return MIN (hand->LeftBoundary(), avatars->LeftBoundarySelf());
}

Player* DuelLayers::getRenderedPlayer()
{
    return observer->players[mPlayerViewIndex]; 
};

Player* DuelLayers::getRenderedPlayerOpponent()
{ 
    return observer->players[mPlayerViewIndex]->opponent(); 
};
