#ifndef _BOOSTER_OPENING_H_
#define _BOOSTER_OPENING_H_

#include <map>
#include <string>
#include <vector>
#include <JGE.h>

#include "WResource_Fwd.h"
#include "InspectTilt.h"

class MTGCard;

/*
** The animation played when the player opens a booster: the pack is torn open, then its cards are
** turned over one at a time, the rarest ones last.
**
** This class only draws. The cards already belong to the player when it starts, so it can be skipped,
** or interrupted, at any moment.
*/
class BoosterOpening
{
public:
    static void drawWrapper(JQuad * photo, float x, float y, float w, float h,
                            const int * tint, const InspectTilt& tilt, float weight);
    struct Pull
    {
        MTGCard * card;
        bool isNew; //the player didn't have this card before

        bool foil;
        bool toBinder; //its pocket in the binder of its set was empty

        Pull(MTGCard * card, bool isNew) : card(card), isNew(isNew), foil(false), toBinder(false) {}
    };

    BoosterOpening(const std::string& packName, const std::vector<Pull>& pulls);

    /* key: the button that was just pressed, if any. held: whether the action button is being held down. */
    void Update(float dt, JButton key, bool held);
    void Render();
    /// The binder of a set of this pack, as it was before the pack: cards the player has, cards in all
    void addBinder(int setId, int have, int total);
    bool isFinished() const { return mStage == DONE; }
    bool isSealed() const { return mStage == SEALED; }
    /// A pack of a draft: it is over when the wrapper is gone, the cards are laid out by the draft
    void onlyWrapper() { mOnlyWrapper = true; }
    /// A color of the rainbow, "at" goes round from 0 to 1
    static PIXEL_TYPE rainbow(float at, float alpha);
    static const char * const kFoilSound;

private:
    enum Stage { SEALED, BURST, REVEAL, SETTLE, DONE };
public:
private:
    struct Spark
    {
        float x, y, vx, vy, age, life;
        PIXEL_TYPE color;
    };

    struct BinderView
    {
        int have, total;
        std::string sheet, name;
        int dye[3], ink[3], symbol;
    };
    std::map<int, BinderView> mBinders;
    std::vector<float> mLeft; //when each card that was turned over left the middle, on mClock
    int mPageShown;
    bool mFilled; //a set was completed: celebrated once

    std::string mPackName;
    std::string mPicture; //file name, empty if there is no picture to show
    bool mMeasured; //the picture was there, and gave the pack its size
    bool mOnlyWrapper;
    bool mParty; //foils are celebrated
    bool mSung; //the fanfare of this foil was played
    size_t mFoil; //the place of the first foil; mPulls.size() if there is none
    bool mBlank; //the picture is an empty wrapper: this set never had packs of its own
    std::vector<Pull> mPulls; //in the order they are revealed
    std::vector<Spark> mSparks;
    float mPackWidth, mPackHeight, mCrimpHeight;
    Stage mStage;
    float mClock; //time since the animation started
    float mStageTime; //time since the current stage, or the current card, started
    float mTear; //0: sealed, 1: torn open
    float mHeldTime;
    InspectTilt mTilt;
    float mPullTarget;
    float mGrip; //seconds left to level the pack before the tear
    bool mClassic;
    size_t mCurrent;
    unsigned int mSeed; //of the line along which this pack tears

    void findPicture();
    void measure();
    void keepReady();
    bool isParty() const; //the card in the middle is a foil, and that is celebrated
    int inkOf(size_t i) const;
    void renderParty(float x, float y, bool front);
public:
    /// The file of a picture for this pack ("10E Booster (15 Cards)"), empty if there is none. With several pictures: any, or the first.
    static std::string pictureOf(const std::string& packName, bool any);
    /// The color of the wrapper of a pack that has no picture
    static const int * foilOf(const std::string& packName);
    /// What is printed on a pack that has no picture. scale 1 is the size it has when it is opened
    static void drawLabel(const std::string& packName, MTGCard * card, float x, float top, float width, float scale, int alpha);
    static const float kHeight; //of a pack at scale 1
private:
    JQuadPtr getPicture() const;
    float getLift(float x) const;
    float flipDelay() const;
    float flipTime() const;
    bool isFaceUp() const;
    void startStage(Stage stage);
    void updateTear(float dt, bool pressed, bool held);
    void updateReveal(float dt, bool pressed, bool held);
    void nextCard();
    void addSparks(float x, float y, int count, float speed, PIXEL_TYPE color);
    void updateSparks(float dt);

    void renderPack(float y, float alpha);
    const int * getFoil() const;
    float burst() const;
    float leaving() const;
    float noise(int i) const;
    float jag(float at) const;
    float tearLine(float x) const;
    float tornTo() const;
    float mouth() const;
    bool lips(float x, float& front, float& back) const;
    void cardPlace(float& x, float& y, float& height) const;
    void renderInside(float x, float y, float width, float height, float across, int alpha);
    void renderFirstCard(float left, float top, bool behindFront);
    void renderOpenTop(JQuad * picture, float left, float top, int alpha, const int * tint);
    void renderStrip(JQuad * picture, float left, float top, int alpha, const int * tint);
    void renderGlare(JQuad * picture, float left, float top, int alpha);
    void renderPlainPack(float left, float top, int alpha);
    void renderPackLabel(float left, float top, int alpha);
    void renderStack();
    void pilePlace(size_t below, float& x, float& y) const;
    void renderPile(size_t first, float x, float y, float height, float spread);
    void renderBack(float x, float y, float height, float turn, float squeeze);
    float flown(size_t i) const; //0: just left the middle, 1: arrived
    float binderOpen() const;
    void renderBinder();
    void renderFlights();
    void renderKept();
    void leaveMiddle(size_t i);
    void renderCurrentCard();
    void renderRevealedCards();
    void renderSparks();
    void renderHelp();
};

#endif
