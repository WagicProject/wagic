#ifndef _COACH_H_
#define _COACH_H_

#include <JGE.h>
#include <string>

class GameObserver;
class MTGCardInstance;

/** Sits next to a new player in the first real duels. It says something only when the player hesitates, or is about to miss
    something: a land, a creature, an attack, or that nobody is left to block. What the player did alone twice is not said any more
    (Learning::alone), and "First-time tips" in the options turns all of it off. */
class Coach
{
public:
    //NULL when there is nobody to help. practice: in a mini duel it helps everybody, and remembers nothing
    static Coach * create(GameObserver * game, bool practice = false);

    void update(float dt);
    void render();
    bool takes(JButton key); //true: the next phase has to wait, there is something to say first
    void say(const std::string& text);

private:
    enum Kind { LAND, CREATURE, ATTACK, HOME, KINDS };

    Coach(GameObserver * game, bool practice);
    bool isMyMove() const; //the game waits for the player, and for nothing else
    bool wants(Kind kind) const;
    std::string hint(Kind kind) const; //what there is to say about it now, or nothing
    bool speak(Kind kind);
    void look(); //what did the player do alone?
    void didAlone(Kind kind);
    MTGCardInstance * playable(bool land) const;

    GameObserver * mGame;
    bool mPractice;
    std::string mText;
    float mTime, mIdle, mLook;
    int mTurn;
    bool mHinted[KINDS], mDone[KINDS]; //in this turn
    bool mCould[KINDS];
    bool mStopped; //the next phase waited once in this turn: that is enough
};

#endif
