#ifndef _CARDSELECTOR_H_
#define _CARDSELECTOR_H_

#include <vector>
#include <stack>
#include "CardGui.h"
#include "GuiLayers.h"
#include "Pos.h"

using std::vector;

class PlayGuiObject;
class DuelLayers;

// The X lib annoyingly defines True to be 1, leading to
// hard to understand syntax errors. Not using it, so it's
// safe to undefine it.
#ifdef True
#undef True
#endif

template<typename T>
struct LimitorFunctor
{
    virtual bool select(T*) = 0;
    virtual bool greyout(T*) = 0;
    typedef T Target;
};

class CardSelectorBase: public GuiLayer
{
public:

    CardSelectorBase(GameObserver *observer, int inDrawMode = DrawMode::kNormal) :
        GuiLayer(observer), mDrawMode(inDrawMode)

    {
    }
    ;
    virtual void Add(PlayGuiObject*) = 0;
    virtual void Remove(PlayGuiObject*) = 0;
    virtual bool CheckUserInput(JButton key) = 0;
    virtual void PushLimitor() = 0;
    virtual void PopLimitor() = 0;
    virtual void Limit(LimitorFunctor<PlayGuiObject>* inLimitor, CardView::SelectorZone inZone) = 0;
    virtual void Push() = 0;
    virtual void Pop() = 0;
    virtual PlayGuiObject * chosen() const { return NULL; } //where the cursor is
    virtual void choose(PlayGuiObject *) {}
    virtual void enter(CardView::SelectorZone) {}
    virtual void forget() {}
    virtual int GetDrawMode()
    {
        return mDrawMode;
    }

protected:
    int mDrawMode;
};

class CardSelector: public CardSelectorBase
{
public:
    struct SelectorMemory
    {
        PlayGuiObject* object;
        float x, y;
        SelectorMemory(PlayGuiObject* object);
        SelectorMemory();
    };

protected:
    vector<PlayGuiObject*> cards;
    PlayGuiObject* active;
    DuelLayers* duel;
    LimitorFunctor<PlayGuiObject>* limitor;
    Pos bigpos;
    map<const CardView::SelectorZone, SelectorMemory> lasts;
    stack<pair<LimitorFunctor<PlayGuiObject>*, CardView::SelectorZone> > limitorStack;
    stack<SelectorMemory> memoryStack;

    PlayGuiObject* fetchMemory(SelectorMemory&);
    float timer;
    float pointerX, pointerY, pointerRest;
    float mOver; //how long the pointer has been on the same card
    float shownX, shownY; //where the pointer is drawn: it eases towards the chosen card
    void easePointer(float dt);
#ifdef PSP
    PlayGuiObject * mReading;
    float mReadTime;
    bool mFlyingTip;
#endif
    bool pointing, overTarget;
    void renderPointer();
    void changeFocus(PlayGuiObject * previous);
    vector<PlayGuiObject*> mWaiting; //the spells and abilities on the stack that can be chosen, see showStack
    SelectorMemory mBefore; //where the cursor was before it went to them

public:
    CardSelector(GameObserver *observer, DuelLayers*);
    void UpdatePointer(float dt, bool enabled);
    bool pointingAtSpace() const { return pointing && !overTarget; }
    bool isPointing() const { return pointing; }
    void showStack(const vector<PlayGuiObject*>& waiting, bool isAsked);
    bool isOnStack() const; //the chosen card is one of them
    bool showsAtRight() const { return bigpos.x > SCREEN_WIDTH_F / 2; } //the large card
    bool showsCard() const; //is there a large card?
    void Add(PlayGuiObject*);
    void Remove(PlayGuiObject*);
    bool CheckUserInput(JButton key);
    void Update(float dt);
    void Render();
    PlayGuiObject * chosen() const { return active; }
    void choose(PlayGuiObject * target);
    void enter(CardView::SelectorZone zone); //the cursor goes to the card of this zone where it was last
    void forget(); //what Push kept, without going back there
    void Push();
    void Pop();

    void Limit(LimitorFunctor<PlayGuiObject>* limitor, CardView::SelectorZone);
    void PushLimitor();
    void PopLimitor();

    typedef PlayGuiObject Target;
};

typedef LimitorFunctor<CardSelector::Target> Limitor;

struct Exp
{
    static inline bool test(CardSelector::Target*, CardSelector::Target*);
};

#endif
