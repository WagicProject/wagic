#ifndef _SHELFMOTION_H_
#define _SHELFMOTION_H_

#include <algorithm>
#include <JGE.h>
#include "GameOptions.h"
#include "PanelLook.h"

/** Going up or down on a bookcase of the collection, the same for the binders and the trophies. Between the two shelves
    of a case the mark under the chosen thing travels; to another case, the wood and all that stands on it move as one.
    Option "Moving binder shelves". */
class ShelfMotion
{
public:
    static float top() { return 22; } //what moves is between the title and the plate under the shelf
    static float height() { return 186; }

    ShelfMotion() : mStep(1), mDirection(0) {}
    void stop() { mStep = 1; }
    void start(int direction) //1: down
    {
        mDirection = direction;
        mStep = options[Options::NOSHELFMOTION].number ? 1.0f : 0.0f;
    }
    void update(float dt) { mStep = std::min(1.0f, mStep + dt / 0.18f); }
    bool moving() const { return mStep < 1; }
    float eased() const { return mStep * mStep * (3 - 2 * mStep); }

    //How far from its place the new case still is, and the one that leaves
    float shift() const { return (float) (int) (height() * (1 - eased()) + 0.5f) * mDirection; }
    float shiftOfOld() const { return shift() - height() * mDirection; }

    static void wood(JQuad * background, float offset)
    {
        JQuad part(background->mTex, 0, top(), background->mWidth, height());
        JRenderer::GetInstance()->RenderQuad(&part, 0, top() + offset, 0, SCREEN_WIDTH_F / background->mWidth, 1);
    }
    //the second shelf of a case
    static void plank(JQuad * background, float offset)
    {
        JQuad part(background->mTex, 0, 196, background->mWidth, 16);
        JRenderer::GetInstance()->RenderQuad(&part, 0, 103 + offset, 0, SCREEN_WIDTH_F / background->mWidth, 0.75f);
    }
    //Covers what stands out above and below, even on renderers where SetClip is a no-op
    static void mask(JQuad * background)
    {
        JRenderer * r = JRenderer::GetInstance();
        const float end = top() + height();
        JQuad head(background->mTex, 0, 0, background->mWidth, top());
        JQuad foot(background->mTex, 0, end, background->mWidth, SCREEN_HEIGHT_F - end);
        r->RenderQuad(&head, 0, 0, 0, SCREEN_WIDTH_F / background->mWidth, 1);
        r->RenderQuad(&foot, 0, end, 0, SCREEN_WIDTH_F / background->mWidth, 1);
    }

    //The mark on its way from one shelf of the case to the other, with its trail. x, y: where it goes, and then where it is now
    void travel(float& x, float& y, float fromX, float fromY) const
    {
        const float t = eased(), trail = 4 * t * (1 - t);
        x += (fromX - x) * (1 - t);
        y += (fromY - y) * (1 - t);
        JRenderer::GetInstance()->FillRect(x - 1, y + 4 - (mDirection > 0 ? 17 : 0), 2, 17, PanelLook::gold((int) (185 * trail)));
        SimpleMenu::RenderStar(x, y + 4, 8 * trail, 11 * trail, 2 * trail, PanelLook::gold((int) (220 * trail)));
    }

private:
    float mStep;
    int mDirection;
};

#endif
