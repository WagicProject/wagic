#ifndef _SPEECH_H_
#define _SPEECH_H_

#include <string>

/** How the game speaks to a new player: one sentence in a small box, and a glow around what it is about.
    Used by the mini duels (Lesson), the coach of the first real duels, and the lessons of the shop and the deck editor (Tip). */
namespace Speech
{
    const float kFadeIn = 0.25f; //seconds a new sentence needs to come

    /** x, y: the upper left corner. time: since this sentence came. next: {ok} goes on, and the box says so.
        wrong: seconds left of the shake after a button that does not help now. Returns the height of the box */
    float say(const std::string& text, float x, float y, float width, float time, bool next = false, float wrong = 0);
    float height(const std::string& text, float width, bool next = false);
    //A frame of light that breathes. dark: how much the rest of the screen darkens, 0 to 255
    void glow(float x, float y, float width, float height, float time, int dark = 0);
}

#endif
