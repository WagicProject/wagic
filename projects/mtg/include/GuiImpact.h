#ifndef _GUI_IMPACT_H_
#define _GUI_IMPACT_H_

#include <string>
#include <vector>
#include "GuiLayers.h"
#include "Surprises.h"

struct Pos;
struct GuiAvatar;

/*
** Shows what hurts: numbers that float away from whatever lost (or gained) life, a nudge, a flash and a sound.
** It only listens to what happens in the game and draws, it never changes anything.
*/
class GuiImpact: public GuiLayer
{
public:
    GuiImpact(DuelLayers * duelLayers);

    virtual void Update(float dt);
    virtual void Render();
    virtual int receiveEventPlus(WEvent * event);

private:
    enum Kind { DAMAGE, LIFE, POISON };

    struct Number
    {
        Kind kind;
        const void * target; //only used to recognize it, never to access it
        int amount;
        float x, y, direction, age;
    };

    struct Flash
    {
        float x, y, width, height, age;
    };

    struct Shake
    {
        float strength, age;
    };

    //A lot of damage in one turn: the screen cracks around the portrait, and the sum of the turn is slammed next to it
    enum { CRACKS = 9, CRACK_POINTS = 6, SHARDS = 14 };
    struct Turn
    {
        int damage; //taken in this turn
        int shown; //how much of it was already celebrated
        float since; //the last hit
    };
    struct Slam
    {
        int amount;
        float age, x, y, power;
        float crackX[CRACKS][CRACK_POINTS], crackY[CRACKS][CRACK_POINTS];
        float shardX[SHARDS], shardY[SHARDS];
    };
    Turn mTurns[2]; //the player's and the opponent's
    Slam mSlams[2];
    int mTurnNumber;
    Lost mLost;
    Flock mFlock;
    void startSlam(int side);
    void renderSlam(int side);

    std::vector<Number> mNumbers;
    std::vector<Flash> mFlashes;
    Shake mShakes[2]; //of the portraits: the player's and the opponent's
    float mHurt; //the edges of the screen are red when the player is hit
    float mClock;
    std::string mLastSound;
    float mLastSoundTime;
    float mDealUntil; //the cards drawn right after a shuffle (the first hand, a mulligan) make no sound of their own

    void hitPlayer(Player * player, int amount, Kind kind);
    void hitCard(MTGCardInstance * card, int amount);
    void addNumber(Kind kind, const void * target, int amount, float x, float y, float direction);
    void playSound(const std::string& name);
    void updateShake(Shake& shake, GuiAvatar * avatar, float dt);
};

#endif
