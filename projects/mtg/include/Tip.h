#ifndef _TIP_H_
#define _TIP_H_

#include <JGE.h>

/** The sentence a place (the shop, the deck editor ...) says to a new player. The place decides again and again which one fits now
    (say), and nothing is shown while there is none. A sentence with "next" waits until {ok} was pressed, the others go away
    when the player has done what they are about. */
class Tip
{
public:
    Tip() : mText(0), mTime(0), mNext(false) {}

    void say(const char * text, bool next = false); //NULL: nothing
    void update(float dt) { mTime += dt; }
    //True: {ok} was for the sentence, which has been read. Who presses very fast does not skip one unseen
    bool reads(JButton key);
    bool waits() const { return mText && mNext; }
    bool isShown() const { return mText != 0; }
    void render(float x, float y, float width) const;

private:
    const char * mText;
    float mTime;
    bool mNext;
};

#endif
