#include "PrecompiledHeader.h"
#include "Learning.h"

#include "PlayGuiObject.h"
#include "CardGui.h"
#include "CardSelector.h"
#include "GuiHand.h"
#include "Closest.cpp"
#include "GameObserver.h"
#include "GameOptions.h"
#include "InspectTilt.h"
#include "SimpleMenu.h"

namespace
{
    const float kOverCard = 0.18f; //the pointer passes over many cards: only the one where it stays is shown large
}

struct CardSelectorLeft: public Exp
{
    static inline bool test(CardSelector::Target* ref, CardSelector::Target* test)
    {
        return ref->x - test->x > fabs(ref->y - test->y);
    }
};
struct CardSelectorRight: public Exp
{
    static inline bool test(CardSelector::Target* ref, CardSelector::Target* test)
    {
        return test->x - ref->x > fabs(ref->y - test->y);
    }
};
struct CardSelectorUp: public Exp
{
    static inline bool test(CardSelector::Target* ref, CardSelector::Target* test)
    {
        return ref->y - test->y > fabs(ref->x - test->x);
    }
};
struct CardSelectorDown: public Exp
{
    static inline bool test(CardSelector::Target* ref, CardSelector::Target* test)
    {
        return test->y - ref->y > fabs(ref->x - test->x);
    }
};
struct CardSelectorDiff: public Exp
{
    static inline bool test(CardSelector::Target* ref, CardSelector::Target* test)
    {
        return ref != test;
    }
};
struct CardSelectorTrue: public Exp
{
    static inline bool test(CardSelector::Target*, CardSelector::Target*)
    {
        return true;
    }
};

CardSelector::SelectorMemory::SelectorMemory(PlayGuiObject* object) :
    object(object)
{
    if (object)
    {
        x = object->x;
        y = object->y;
    }
}
CardSelector::SelectorMemory::SelectorMemory()
{
    object = NULL;
    x = y = 0;
}

CardSelector::CardSelector(GameObserver *observer, DuelLayers* duel) :
    CardSelectorBase(observer), active(NULL), duel(duel), limitor(NULL), bigpos(300, 145, 1.0, 0.0, 220), timer(0.0f),
    pointerX(0), pointerY(0), pointerRest(0), mOver(0), shownX(0), shownY(0), pointing(false), overTarget(false)
{
#ifdef PSP
    mReading = NULL;
    mReadTime = 0;
    mFlyingTip = false;
#endif
}

void CardSelector::Add(CardSelector::Target* target)
{
    if (NULL == active)
        if (NULL == limitor || limitor->select(active))
            active = target;
    CardView* c = dynamic_cast<CardView*> (target);
    if (c)
        c->zoom = 1.0f;
    c = dynamic_cast<CardView*> (active);
    if (c)
        c->zoom = 1.4f;
    cards.push_back(target);
}

void CardSelector::Remove(CardSelector::Target* card)
{
    mWaiting.erase(std::remove(mWaiting.begin(), mWaiting.end(), card), mWaiting.end());
    for (vector<Target*>::iterator it = cards.begin(); it != cards.end(); ++it)
        if (card == *it)
        {
            if (active == *it)
            {
                pointing = false;
                CardView* c = dynamic_cast<CardView*> (active);
                if (c)
                    c->zoom = 1.0f;
                active = closest<CardSelectorDiff> (cards, limitor, active);
                c = dynamic_cast<CardView*> (active);
                if (c)
                    c->zoom = 1.4f;
            }
            if (active == *it)
                active = NULL;
            cards.erase(it);
            return;
        }
}

CardSelector::Target* CardSelector::fetchMemory(SelectorMemory& memory)
{
    if (NULL == memory.object)
        return NULL;
    for (vector<Target*>::iterator it = cards.begin(); it != cards.end(); ++it)
        if (*it == memory.object)
        {
            if ((NULL == limitor) || (limitor->select(memory.object)))
                return memory.object;
            else
                break;
        }
    // We come here if the card is not in the selector any more, or if
    // it is there but it is now refused by the limitor.
    return closest<CardSelectorTrue> (cards, limitor, memory.x, memory.y);
}

void CardSelector::Push()
{
    memoryStack.push(SelectorMemory(active));
}

void CardSelector::Pop()
{
    Target* oldactive = active;
    if (!memoryStack.empty())
    {
        active = fetchMemory(memoryStack.top());
        memoryStack.pop();
        CardView::SelectorZone oldowner;
        if (CardView *q = dynamic_cast<CardView*>(oldactive))
            oldowner = q->owner;
        else
            oldowner = CardView::nullZone;
        if (CardView::nullZone != oldowner)
            lasts[oldowner] = SelectorMemory(oldactive);
    }
    if (active != oldactive)
    {
        timer = 1;
        {
            CardView* c = dynamic_cast<CardView*> (oldactive);
            if (c)
                c->zoom = 1.0f;
        } //Is this needed, I think it is one in Leaving(0) ?
        {
            CardView* c = dynamic_cast<CardView*> (active);
            if (c)
                c->zoom = 1.4f;
        } //Is this needed, I think it is one in Entering() ?
        if (oldactive)
            oldactive->Leaving(JGE_BTN_NONE);
        if (active)
            active->Entering();
    }
}

bool CardSelector::CheckUserInput(JButton key)
{
    if (key == JGE_BTN_LEFT || key == JGE_BTN_RIGHT || key == JGE_BTN_UP || key == JGE_BTN_DOWN
        || key == JGE_BTN_OK || key == JGE_BTN_SEC)
        pointing = false;
    if (!active)
    {
        for (vector<Target*>::iterator it = cards.begin(); it != cards.end(); ++it)
            if ((NULL == limitor) || (limitor->select(*it)))
            {
                active = *it;
                active->Entering();
                return true;
            }
        return true;
    }
    Target* oldactive = active;
    timer = 1; //the big picture of the card is shown again
    int x,y;
    JGE* jge = observer->getInput();
    if(!jge) return false;
    if(jge->GetLeftClickCoordinates(x, y))
    {
        active = closest<CardSelectorTrue> (cards, limitor, static_cast<float> (x), static_cast<float> (y));
    }

    switch (key)
    {
    case JGE_BTN_SEC:
        observer->cancelCurrentAction();
        goto switch_active;
        break;
    case JGE_BTN_OK:
        observer->ButtonPressed(active);
        goto switch_active;
        break;
    case JGE_BTN_LEFT:
        active = closest<CardSelectorLeft> (cards, limitor, active);
        break;
    case JGE_BTN_RIGHT:
        active = closest<CardSelectorRight> (cards, limitor, active);
        break;
    case JGE_BTN_UP:
        active = closest<CardSelectorUp> (cards, limitor, active);
        break;
    case JGE_BTN_DOWN:
        active = closest<CardSelectorDown> (cards, limitor, active);
        break;
    case JGE_BTN_CANCEL:
#ifdef PSP
        if (!options[Options::NOREMINDERS].number) mFlyingTip = false;
#endif
        mDrawMode = mDrawMode == DrawMode::kText ? DrawMode::kNormal : DrawMode::kText; //never without any large card: nothing said how to get it back
        if (mDrawMode == DrawMode::kText)
            options[Options::DISABLECARDS].number = 1;
        else
            options[Options::DISABLECARDS].number = 0;
        return true;
    default:
      {
        if(!jge->GetLeftClickCoordinates(x, y))
        {
          return false;
        }
      }
    }
    if(key != JGE_BTN_NONE)
    {
      if (active != oldactive)
      {
          CardView::SelectorZone oldowner, owner;
          if (CardView *q = dynamic_cast<CardView*>(oldactive))
              oldowner = q->owner;
          else
              oldowner = CardView::nullZone;
          if (CardView *q = dynamic_cast<CardView*>(active))
              owner = q->owner;
          else
              owner = CardView::nullZone;
          if (oldowner != owner)
          {
              if (CardView::nullZone != owner)
              {
                  if (PlayGuiObject* old = fetchMemory(lasts[owner]))
                      switch (key)
                      {
                      case JGE_BTN_LEFT:
                          if (old->x < oldactive->x)
                              active = old;
                          break;
                      case JGE_BTN_RIGHT:
                          if (old->x > oldactive->x)
                              active = old;
                          break;
                      case JGE_BTN_UP:
                          if (old->y < oldactive->y)
                              active = old;
                          break;
                      case JGE_BTN_DOWN:
                          if (old->y > oldactive->y)
                              active = old;
                          break;
                      default:
                          if (old)
                              active = old;
                          break;
                      }
              }
              lasts[oldowner] = SelectorMemory(oldactive);
          }
      }
      else
      {
          // active card hasn't changed - that means we're probably at an edge of the battlefield.
          // check if we're not already a selected avatar - if not, select one depending whether we're going up/down.
          GuiAvatar* avatar = dynamic_cast<GuiAvatar*> (active);
          if (!avatar)
          {
              if (key == JGE_BTN_DOWN)
              {
                  active = duel->GetAvatars()->GetSelf();
              }
              else if (key == JGE_BTN_UP)
              {
                  active = duel->GetAvatars()->GetOpponent();
              }
          }
      }
    }

switch_active:
    changeFocus(oldactive);
    return true;
}

void CardSelector::changeFocus(PlayGuiObject * previous)
{
    if (active == previous) return;
    if (previous)
    {
        previous->zoom = 1;
        previous->Leaving(JGE_BTN_NONE);
    }
    if (active)
    {
        active->zoom = 1.4f;
        active->Entering();
    }
}

void CardSelector::choose(PlayGuiObject * target)
{
    if (!target || (limitor && !limitor->select(target))) return;
    PlayGuiObject * previous = active;
    active = target;
    changeFocus(previous);
}

void CardSelector::enter(CardView::SelectorZone zone)
{
    PlayGuiObject * target = NULL;
    for (size_t i = 0; i < cards.size(); ++i)
    {
        CardView * card = dynamic_cast<CardView *>(cards[i]);
        if (card && card->owner == zone && (!target || cards[i] == lasts[zone].object))
            target = cards[i];
    }
    timer = 1;
    if (!target || target == active)
        return;
    CardView * from = dynamic_cast<CardView *>(active);
    lasts[from ? from->owner : CardView::nullZone] = SelectorMemory(active);
    choose(target);
}

void CardSelector::forget()
{
    if (!memoryStack.empty())
        memoryStack.pop();
}

//The spells and abilities that wait. When the player is asked about them, the cursor goes to the newest, so that its card is shown
//large at once, and back when they are gone, unless the player has gone elsewhere
void CardSelector::showStack(const vector<PlayGuiObject*>& waiting, bool isAsked)
{
    if (waiting == mWaiting && !isAsked)
        return;
    const bool wasOnStack = isOnStack();
    if (!wasOnStack)
        mBefore = SelectorMemory(active);
    for (size_t i = 0; i < mWaiting.size(); ++i)
        if (std::find(waiting.begin(), waiting.end(), mWaiting[i]) == waiting.end())
        {
            if (active == mWaiting[i])
            {
                active->Leaving(JGE_BTN_NONE);
                active->zoom = 1;
                active = NULL;
            }
            vector<Target*>::iterator it = std::find(cards.begin(), cards.end(), mWaiting[i]);
            if (it != cards.end())
                cards.erase(it);
        }
    for (size_t i = 0; i < waiting.size(); ++i)
        if (std::find(mWaiting.begin(), mWaiting.end(), waiting[i]) == mWaiting.end())
            cards.push_back(waiting[i]);
    mWaiting = waiting;
    if (mWaiting.size() && (isAsked || !active))
    {
        pointing = false;
        choose(mWaiting.back());
    }
    else if (!active && (active = fetchMemory(mBefore)))
    {
        timer = 1;
        changeFocus(NULL);
    }
}

bool CardSelector::isOnStack() const
{
    return active && std::find(mWaiting.begin(), mWaiting.end(), active) != mWaiting.end();
}

bool CardSelector::showsCard() const
{
    if (isOnStack())
        return true;
    return dynamic_cast<CardView *>(active) && (!pointing || (overTarget && mOver >= kOverCard))
        && (timer > 0 || options[Options::PREVIEW_SECONDS].number <= 0);
}

void CardSelector::UpdatePointer(float dt, bool enabled)
{
    JGE * input = observer->getInput();
    if (!enabled || !input || options[Options::NODUELPOINTER].number)
    {
        pointing = false;
        return;
    }

    const float dx = InspectTilt::axis(input->GetAnalogX());
    const float dy = InspectTilt::axis(input->GetAnalogY());
    if (dx == 0 && dy == 0)
    {
        if (!pointing) return;
        pointerRest += dt;
        mOver += dt;
        if (overTarget && pointerRest > 1.2f) pointing = false;
        easePointer(dt);
        return;
    }

    if (!pointing)
    {
        pointerX = active ? active->actX : SCREEN_WIDTH_F / 2;
        pointerY = active ? active->actY : SCREEN_HEIGHT_F / 2;
        pointing = true;
        shownX = pointerX;
        shownY = pointerY;
    }
    pointerRest = 0;
    const float strength = sqrtf(dx * dx + dy * dy);
    const float speed = 95 + 440 * std::min(1.f, strength);
    const float step = speed * std::min(dt, 0.05f) / std::max(1.f, strength);
    pointerX = std::max(9.f, std::min(SCREEN_WIDTH_F - 9, pointerX + dx * step));
    pointerY = std::max(11.f, std::min(SCREEN_HEIGHT_F - 11, pointerY + dy * step));

    // Keep the aiming point free of the snap so a slow push can leave a card.
    // The nearest visible centre wins even in tightly overlapped rows.
    Target * nearest = NULL;
    float best = 26 * 26;
    GuiAvatar * self = duel->GetAvatars()->GetSelf();
    GuiAvatar * opponent = duel->GetAvatars()->GetOpponent();
    for (size_t i = 0; i < cards.size(); ++i)
    {
        Target * target = cards[i];
        if (target->alpha <= 0 || target->actA < 32 || (limitor && !limitor->select(target))) continue;
        float x = target->actX, y = target->actY;
        if (target == self)
        {
            x -= 17;
            y -= 23;
        }
        else if (target == opponent)
        {
            x += 17;
            y += 23;
        }
        else if (std::find(mWaiting.begin(), mWaiting.end(), target) != mWaiting.end())
            x = std::max(x - ActionStack::kPanelWidth / 2, std::min(x + ActionStack::kPanelWidth / 2, pointerX)); //a whole line
        const float offsetX = pointerX - x, offsetY = pointerY - y;
        const float distance = offsetX * offsetX + offsetY * offsetY;
        if (distance < best)
        {
            best = distance;
            nearest = target;
        }
    }
    mOver = nearest && nearest == active && overTarget ? mOver + dt : 0;
    overTarget = nearest != NULL;
    timer = overTarget ? 1.f : 0.f;
    if (nearest && nearest != active)
    {
        Target * previous = active;
        active = nearest;
        changeFocus(previous);
    }
    easePointer(dt);
}

//The tip leans towards the middle of the chosen card, without trapping the stick
void CardSelector::easePointer(float dt)
{
    float x = pointerX, y = pointerY;
    if (overTarget && dynamic_cast<CardView *>(active))
    {
        x += (active->actX - x) * 0.4f;
        y += (active->actY - y) * 0.4f;
    }
    const float step = dt <= 0 ? 0 : dt / (dt + 0.03f);
    shownX += (x - shownX) * step;
    shownY += (y - shownY) * step;
}

//A gilded arrow with a soft light where it touches a card. It fades once it has done its work.
void CardSelector::renderPointer()
{
    JQuadPtr sheet = WResourceManager::Instance()->RetrieveTempQuad("duel_pointer.png");
    if (!sheet) return;
    JRenderer * renderer = JRenderer::GetInstance();
    const float fade = overTarget ? std::max(0.f, std::min(1.f, (1.2f - pointerRest) / 0.35f)) : pointerRest > 3 ? 0.7f : 1.f;
    const int alpha = (int) (255 * fade);
    if (overTarget)
    {
        JQuad light(sheet->mTex, 0, 32, 32, 32);
        light.SetHotSpot(16, 16);
        light.SetColor(SCREEN_COLOR(alpha * 3 / 5, 255, 206, 110));
        renderer->SetTexBlend(BLEND_SRC_ALPHA, BLEND_ONE);
        renderer->RenderQuad(&light, shownX, shownY, 0, 1.3f, 1.3f);
        renderer->SetTexBlend(BLEND_SRC_ALPHA, BLEND_ONE_MINUS_SRC_ALPHA);
    }
    JQuad shadow(sheet->mTex, 32, 0, 32, 32);
    shadow.SetHotSpot(3, 2);
    shadow.SetColor(SCREEN_COLOR(alpha * 2 / 5, 0, 0, 0));
    const float height = overTarget ? 1.2f : 2.6f; //it comes down on a card
    renderer->RenderQuad(&shadow, shownX + height, shownY + height * 1.3f);
    JQuad arrow(sheet->mTex, 0, 0, 32, 32);
    arrow.SetHotSpot(3, 2);
    arrow.SetColor(SCREEN_COLOR(alpha, 255, 255, 255));
    renderer->RenderQuad(&arrow, shownX, shownY);
}

void CardSelector::Update(float dt)
{
    float boundary = duel->RightBoundary();
    float position = boundary - CardGui::BigWidth / 2;
    if (CardView* c = dynamic_cast<CardView*>(active))
        if ((c->x + CardGui::Width / 2 > position - CardGui::BigWidth / 2) && (c->x - CardGui::Width / 2 < position
                        + CardGui::BigWidth / 2))
            position = CardGui::BigWidth / 2 - 10;
    //with the list of the spells at the top, the large card is at the left, and the list beside it. For a card at the left it is the other way round
    if (mWaiting.size() && position > CardGui::BigWidth / 2)
    {
        CardView * c = dynamic_cast<CardView*>(active);
        if (!c || c->x - CardGui::Width / 2 > CardGui::BigWidth * 0.9f)
            position = CardGui::BigWidth / 2;
    }
    if (position < CardGui::BigWidth / 2)
        position = CardGui::BigWidth / 2;
    bigpos.x = position;
    bigpos.Update(dt);
#ifdef PSP
    // Wait for the enlarged preview to settle. Never identify a hidden card.
    if (mReading != active || !hasFocus || mDrawMode == DrawMode::kHidden ||
        (pointing && !overTarget) || (timer <= 0 && options[Options::PREVIEW_SECONDS].number > 0))
    {
        mReading = active;
        mReadTime = 0;
        mFlyingTip = false;
    }
    else if (active && mReadTime < .45f && !(options.seenTips & (1 << Learning::FLYING)))
    {
        mReadTime += std::min(dt, .1f);
        if (mReadTime >= .45f)
        {
            CardView * view = dynamic_cast<CardView *>(active);
            MTGCardInstance * card = view ? view->getCard() : NULL;
            if (card && !card->isFacedown && !card->isMorphed &&
                (card->currentZone == observer->localPlayer()->game->hand || card->isInPlay(observer)) &&
                card->has(Constants::FLYING))
                mFlyingTip = Learning::first(Learning::FLYING);
        }
    }
#endif
    //what i really wanted for this was when you remove your finger from the screen or the pointer of your mouse from the screen area
    //i wanted it to reduce the show timer to 0, which keeps the big image from displaying. 
    //couldn't find a method to check if the finger was still touching the screen that wouldn't break mouse support.
    //so instead regitering movement resets the timer, which is set to display for about 5 secs;
    //if it gets too annoying we can increase or remove this.
    //that was 800 frames: 13 seconds at best, less where the game runs faster. Now it is a number of seconds from the options,
    //and 0 there means that the card stays as long as it is selected
    const int seconds = options[Options::PREVIEW_SECONDS].number;
    if (seconds > 0 && timer > 0)
        timer -= dt / seconds;
}

void CardSelector::Render()
{
    if (active)
    {
        if (isOnStack())
        {
            //what has resolved since the last update has no ability any more
            Interruptible * waiting = static_cast<Interruptible *>(active);
            if (waiting->state == NOT_RESOLVED && waiting->card())
                CardGui::DrawCard(waiting->card(), Pos(bigpos.x, bigpos.y - 4, bigpos.zoom * 0.8f, 0, bigpos.alpha), mDrawMode);
        }
        else
            active->Render();
        CardView* card = dynamic_cast<CardView*>(active);
        if (card && !duel->stackLayer()->isChoosing()) //then the card on the stack is the large one
        {
            //if(timer > 0)
                //card->DrawCard(bigpos, mDrawMode);
            if (showsCard())
             {
                 float modx = 0.f;
                 Pos npos = Pos(bigpos.x+modx,bigpos.y-4.f,bigpos.zoom-(bigpos.zoom/5),bigpos.t,bigpos.alpha);
                 card->DrawCard(npos, mDrawMode);
#ifdef PSP
                 if (mFlyingTip && active == mReading && hasFocus && mDrawMode != DrawMode::kHidden)
                 {
                     const float x = npos.x > 240 ? 45 : 250;
                     Learning::flying(x,85,168);
                     if (mDrawMode == DrawMode::kNormal)
                     {
                         JRenderer::GetInstance()->FillRect(x,164,168,25,SCREEN_COLOR(255,15,13,16));
                         SimpleMenu::RenderButtonHint(JGE_BTN_CANCEL,_("Read card"),x+10,168);
                     }
                 }
#endif
             }
        }
    }
    if (pointing && (hasFocus || mWaiting.size())) renderPointer();
}

void CardSelector::Limit(LimitorFunctor<PlayGuiObject>* limitor, CardView::SelectorZone destzone)
{
    pointing = false;
    this->limitor = limitor;
    if (limitor && !limitor->select(active))
    {
        PlayGuiObject* oldactive = active;
        CardView::SelectorZone oldowner;
        if (CardView *q = dynamic_cast<CardView*>(oldactive))
            oldowner = q->owner;
        else
            oldowner = CardView::nullZone;
        if (oldowner != destzone)
        {
            if (CardView::nullZone != destzone)
                if (PlayGuiObject* old = fetchMemory(lasts[destzone]))
                    active = old;
            lasts[oldowner] = SelectorMemory(oldactive);
        }

        if (limitor && !limitor->select(active))
        {
            active = NULL;
            for (vector<PlayGuiObject*>::iterator it = cards.begin(); it != cards.end(); ++it)
                if (limitor->select(*it))
                {
                    active = *it;
                    break;
                }
        }

        if (active != oldactive)
        {
            {
                CardView* c = dynamic_cast<CardView*> (oldactive);
                if (c)
                    c->zoom = 1.0f;
            }
            {
                CardView* c = dynamic_cast<CardView*> (active);
                if (c)
                    c->zoom = 1.4f;
            }
            if (oldactive)
                oldactive->Leaving(JGE_BTN_NONE);
            if (active)
                active->Entering();
        }
    }
}

void CardSelector::PushLimitor()
{
    if (NULL == limitor)
        return;
    CardView::SelectorZone owner;
    if (CardView *q = dynamic_cast<CardView*>(active))
        owner = q->owner;
    else
        owner = CardView::nullZone;
    limitorStack.push(make_pair(limitor, owner));
}

void CardSelector::PopLimitor()
{
    if (limitorStack.empty())
        return;
    Limit(limitorStack.top().first, limitorStack.top().second);
    limitorStack.pop();
}
