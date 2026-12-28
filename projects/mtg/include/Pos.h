#ifndef _POS_H_
#define _POS_H_

#include "JGE.h"

struct Pos
{
    float actX, actY, actZ, actT, actA;
    float x, y, zoom, t, alpha;
    float width, height;
    PIXEL_TYPE mask;
    bool isView; //a card points here: see ViewPtr
    Pos(float, float, float, float, float);
    virtual ~Pos();
    virtual void Update(float dt);
    void UpdateNow();
    virtual void Render();
    void Render(JQuad*);
};

//Where a card is drawn. The drawing is deleted on its own terms, and copies of the card can still point at it:
//the pointer is then NULL, and not the address of something that is gone.
class ViewPtr
{
public:
    ViewPtr() : mPos(NULL) {}
    ViewPtr& operator=(Pos * pos);
    operator Pos*() const { return get(); }
    Pos * operator->() const { return get(); }
    Pos * get() const;
private:
    Pos * mPos;
};

#endif // _POS_H_
