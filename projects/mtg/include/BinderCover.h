#ifndef _BINDERCOVER_H_
#define _BINDERCOVER_H_

#include <string>
#include <vector>
#include "CoverArt.h"

/** The front of one of the binders the player made: leather in the colour of the binder, the art of a card framed in gold,
    and the name in gilded letters */
class BinderCover
{
public:
    enum Size { SMALL, TALL, BIG }; //56x75 for two shelves, 92x123 for one, 126x168 for "Personalize"
    static float widthOf(Size size);
    static float heightOf(Size size);

    void load(); //the places of the letters
    //False: there is no picture for it. "small" and "ask": see CoverArt
    bool render(const std::string& name, const int * dye, MTGCard * card, float x, float y, Size size, bool chosen, CoverArt& art, bool ask, bool small);

private:
    struct Letter
    {
        short x, y, width;
        float advance;
        Letter() : x(0), y(0), width(0), advance(0) {}
    };
    std::vector<Letter> mLetters; //their places in binder_letters.png
    float widthIn(const std::string& text) const;
    void write(JTexture * sheet, const std::string& text, float centre, float y, float wide, float high, int shade);
};

#endif
