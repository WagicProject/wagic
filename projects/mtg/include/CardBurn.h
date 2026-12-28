#ifndef _CARD_BURN_H_
#define _CARD_BURN_H_

#include <vector>
#include <JGE.h>

class MTGCard;

/*
** A card that was sold goes up in flames. The fire starts in two places and eats the card away in ragged holes;
** a glowing edge runs ahead of the holes, the card chars behind it, and embers rise. The burning card lifts off
** its place meanwhile: what lies under it is often another copy of the same card, and holes would not show on it.
**
** This class only draws, over the place where the card was: nothing waits for it.
*/
class CardBurn
{
public:
    CardBurn();

    /* x, y: the middle of the card. scale: 1 for a card of 200 x 285. */
    void start(MTGCard * card, float x, float y, float scale);
    void Update(float dt);
    void Render();
    bool isActive() const { return mCard != NULL; }

private:
    enum { kCols = 20, kRows = 28 };

    struct Ember
    {
        float x, y, vx, vy, age, life;
    };

    MTGCard * mCard;
    float mX, mY, mScale, mTime;
    float mBurnAt[(kRows + 1) * (kCols + 1)]; //when the fire reaches each point of the card
    std::vector<Ember> mEmbers;

    void place(float& left, float& top, float& width, float& height) const;
    PIXEL_TYPE colorAt(int point) const;
    PIXEL_TYPE glowAt(int point) const;
};

#endif
