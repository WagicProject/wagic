#ifndef _COVERART_H_
#define _COVERART_H_

#include <JGE.h>
#include <map>
#include "MTGDefinitions.h"
#include "WResourceManager.h"

class MTGCard;

/** The art of cards on the things the player keeps cards in: the binders and the deck boxes.
    The whole picture of a card is loaded once, a small averaged copy of what is shown is made, and the big one is let go. */
class CoverArt
{
public:
    enum Crop
    {
        WINDOW, //the art, in the middle
        AROUND, //the art, a little to the left: it goes around the corner of a box
        CARD    //the upper part of the card with its name, without the border
    };

    struct Art
    {
        JTexture * texture;
        float x, y, width, height; //what to show of it
        int alpha;                 //it comes in slowly
        int edge;                  //the colour of the art at its top, 0xRRGGBB
        JQuadPtr keep;
    };

    enum Copies
    {
        NONE,
        KEPT,   //the small copies stay on the memory card, in User/boxart: the next time one is there at once
        CHECKED //the same, and one of an older picture pack is made again. That asks the memory card once more
    };

    explicit CoverArt(bool several = false, Copies copies = NONE); //several: many are on screen at once, their pictures are loaded one after the other
    ~CoverArt();
    void update(float dt) { mTime += dt; }
    void wait(float seconds); //nothing is loaded before that
    void forget();
    //False: it is not there (yet). Width and height are what it covers on the screen. Without "ask" nothing is loaded;
    //with "small" the thumbnail stands in for it, if there is one
    bool find(MTGCard * card, Crop crop, float width, float height, Art& art, bool ask = true, bool small = false);
    //The same without showing it. True: there is nothing more to wait for
    bool fetch(MTGCard * card, Crop crop, float width, float height);

private:
    struct Piece
    {
        JTexture * art;
        int asked;
        float since, used;
        int edge;
        bool looked; //for a copy on the memory card
        Piece() : art(NULL), asked(0), since(0), used(0), edge(-1), looked(false) {}
    };
    typedef std::map<std::pair<int, int>, Piece> Pieces;
    Pieces mPieces;
    bool mSeveral;
    Copies mCopies;
    int mFor;  //the card whose picture is on its way, or -1
    float mAt; //since when
    float mTime;

    void makeRoom();
    CoverArt(const CoverArt&);
    CoverArt& operator=(const CoverArt&);
};

#endif
