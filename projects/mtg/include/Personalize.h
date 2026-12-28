#ifndef _PERSONALIZE_H_
#define _PERSONALIZE_H_

#include <JGE.h>
#include <string>
#include <vector>
#include "CoverArt.h"
#include "DeckBoxes.h"

/** "Personalize": the name, the box, the colour and the picture of a deck, or of one of the player's binders. The lines on the left,
    what it looks like on the right. Whoever shows it calls update and render until it is closed, and save if it goes away before that. */
class Personalize
{
public:
    explicit Personalize(const std::string& name);
    virtual ~Personalize();
    void update(float dt);
    void render();
    bool isClosed() const { return mClosed; }
    void save(); //only if something was changed
    const std::string& name() const { return mName; }

protected:
    enum Line { NAME, BOX, COLOUR, PICTURE, LINES };

    std::vector<int> mPictures; //the cards to choose from. The first is the automatic one
    std::string mName;
    int mCard; //0: automatic
    CoverArt mArt;

    virtual bool has(int) const { return true; }     //is there such a line?
    virtual bool canUse(int line) const = 0;         //or is it grey?
    virtual std::string value(int line) const = 0;
    virtual std::string about(int line) const = 0;   //a few words on it
    virtual void step(int line, int by) = 0;
    virtual void automatic() = 0;
    virtual std::string proper(const std::string& typed) const { return typed; }
    virtual void renderPreview(bool ask) = 0;
    virtual void store() = 0;

    int shownCard() const { return mCard ? mCard : mPictures.empty() ? 0 : mPictures[0]; }
    bool showsPicture() const { return canUse(PICTURE); }
    static std::string nameOfCard(int id);

private:
    int mLine;
    bool mGrid, mClosed, mChanged;
    int mCursor, mTop; //in the grid: the card, and the first row on the screen
    float mStill;      //since something changed, or the cursor moved
    std::string mTyped;

    void press(JButton key);
    void pressGrid(JButton key);
    void stepPicture(int by);
    void openGrid();
    void renderGrid();
};

/** Of a deck */
class PersonalizeDeck: public Personalize
{
public:
    //cards: those of the main deck as it is now, which may not be saved yet
    PersonalizeDeck(int deckId, const std::string& file, const std::string& name, const std::vector<int>& cards);

protected:
    virtual bool canUse(int line) const;
    virtual std::string value(int line) const;
    virtual std::string about(int line) const;
    virtual void step(int line, int by);
    virtual void automatic();
    virtual void renderPreview(bool ask);
    virtual void store();

private:
    int mDeckId, mOwnColour;
    std::string mFile, mOldName;
    DeckLook mLook;
    int box() const { return mLook.box < 0 ? (int) DeckBoxes::LEATHER : mLook.box; }
    int colour() const { return mLook.colour < 0 ? mOwnColour : mLook.colour; }
};

#endif
