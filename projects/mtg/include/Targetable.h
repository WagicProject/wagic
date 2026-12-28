#ifndef _TARGETABLE_H_
#define _TARGETABLE_H_

class MTGCardInstance;

class Targetable
{
protected:
    GameObserver* observer;
public:
    Targetable(GameObserver* observer) : observer(observer) {};
    virtual const string getDisplayName() const = 0;
    virtual MTGCardInstance * asCard() { return NULL; } //the same as a dynamic_cast to a card, which is slow on the PSP
    inline GameObserver* getObserver() { return observer; };
    virtual void setObserver(GameObserver*g) { observer = g; };
};

#endif
