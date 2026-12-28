#ifndef _DRAFTVIEW_H_
#define _DRAFTVIEW_H_

#include <JGE.h>
#include "Draft.h"

/** What the screens of both drafts (against the computer, against a friend) draw the same way */
namespace DraftLook
{
    const float kGridX = 14, kGridY = 40, kStepX = 49, kStepY = 66.5f; //small cards
    const float kBigX = 337, kBigY = 140, kBigHeight = 200; //the card under the cursor
    const float kSideX = 416; //the numbers on the right
    const int kShown[] = { 5, 2, 4, 3, 1 }; //white, blue, black, red, green

    bool fetch(int id, bool thumb, bool foil = false); //loads one picture. False: it was there already, or there is none
    void renderThumb(int id, float x, float y, float scale, int alpha, bool dark = false, bool foil = false);
    void renderBig(int id, float x = kBigX, bool foil = false);
    void renderCounts(const std::vector<int>& cards, int lands); //lands: -1 for cards that are not a deck
    void renderColors(const DraftDeck& deck, float x, float y);
    std::string numbers(const char * text, int one, int two = 0);
    void sound(const char * name);
    //Into the collection, for good. False: they could not be saved. With the name of a draft that goes on: all cards taken in it so
    //far, of which "already" are there. The collection itself remembers how many, so none comes twice after a crash
    bool keep(const std::vector<int>& cards, const std::vector<int>& foils = std::vector<int>(), const std::string& draft = "", size_t already = 0);
}

/** The cards that were taken, in stacks by cost; and the deck made of them: cards in and out, lands, auto-build */
class DraftView
{
public:
    enum Event { NOTHING, CHANGED, READY, LEAVE };

    DraftView();
    void open(const std::vector<int> * pool, DraftDeck * deck, const DraftBrain * brain); //no deck: only to look at. All of it stays the caller's
    void setFoils(const std::vector<int> * foils) { mFoils = foils; } //which of them shine; the caller's too
    void close();
    bool isOpen() const { return mPool != NULL; }
    Event press(JButton key);
    void update(float dt);
    bool load(); //one picture at most; true if it did
    void render(const std::string& right);

private:
    enum Page { PAGE_DECK, PAGE_LEFT, PAGE_LANDS, PAGE_COUNT };
    enum { COLUMNS = 6 };

    const std::vector<int> * mPool;
    DraftDeck * mDeck;
    const DraftBrain * mBrain;
    const std::vector<int> * mFoils;
    std::vector<int> mStacks[COLUMNS]; //the cards on screen by cost
    int mPage, mColumn, mRow, mLandRow;
    float mStill, mNote; //since the cursor moved; how long the line "40 cards are needed" still shows

    int selected() const;
    bool isFoil(int id) const;
    void stack();
    bool moveCard();
    void renderLands();
};

#endif
