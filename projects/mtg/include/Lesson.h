#ifndef _LESSON_H_
#define _LESSON_H_

#include "JGE.h"
#include <string>

class GameObserver;
class MTGCardInstance;

//Leads a new player through a prepared duel (campaigns/Learn to play): one sentence at a time, and a glow around what it is about.
//First it explains, and {ok} goes on. Then the player does it, and the sentence is always about what comes next now: whoever
//takes a creature back from the attack reads the sentence before again.
class Lesson
{
public:
    //NULL when there is no such lesson. again: the player just lost this duel
    static Lesson * create(const std::string& id, GameObserver * game, bool again = false);

    void update(float dt);
    void render();
    bool takes(JButton key); //true: the key was for the lesson, and the duel does not hear of it. JGE_BTN_NONE is a click with the mouse
    bool isOver() const { return mOver; } //the duel is won, and the player has read the last sentence

    struct Step
    {
        const char * text;
        int glow; //what the sentence is about
        int until; //what has to happen
        const char * card; //the card it is about
    };

private:
    Lesson(const Step * steps, GameObserver * game, bool again);
    const Step& now() const;
    bool isDone(const Step& step) const;
    MTGCardInstance * find(const char * name) const;
    bool pointsAt(MTGCardInstance * card) const;
    void placeCursor(MTGCardInstance * card) const;
    void glowAround(float x, float y, float width, float height) const;
    void glowOn(MTGCardInstance * card) const;

    const Step * mSteps;
    GameObserver * mGame;
    int mAt; //the sentence that is shown
    int mFrom; //everything before this is behind the player for good
    float mTime; //since this sentence came
    float mWrong; //since a button was pressed that does not help now, counts down
    bool mOver;
    bool mAgain; //the duel was lost: a word about that first
    int mPlaced; //the sentence for which the cursor was put next to what the player has to go to
    bool mShown; //the duel goes on: no sentence behind the menu
};

#endif
