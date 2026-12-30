#ifndef _GAME_STATE_BINDERS_H_
#define _GAME_STATE_BINDERS_H_

#include <JGE.h>
#include "Tip.h"
#include "GameState.h"
#include "SimpleMenu.h"
#include "Binders.h"
#include "InspectTilt.h"
#include "TrophyPage.h"
#include "ShelfMotion.h"
#include "BinderCover.h"

class MTGCard;
class PlayerData;
class Personalize;

/**
 * The collection. Its tabs: the binders and the trophies. How much of each set the player has is a box in the menu of the binders.
 * The binders: a shelf with one binder per set and the binders the player made,
 * and the pages of the binder that is open, nine pockets a page.
 * The cards the player does not have are there too, in the dark.
 */
class GameStateBinders: public GameState, public JGuiListener
{
public:
    GameStateBinders(GameApp* parent);
    virtual ~GameStateBinders();

    /// How the closed binder of a set looks from the front, with the look the player chose for the binders
    struct Cover
    {
        string sheet; //the picture; the cover is at (126, 0), 88 x 124, to be dyed
        int dye[3], ink[3];
        int symbol; //place in binder_symbols.png, -1 if the set has none there
    };
    static Cover coverOf(int setId);
    static bool holds(MTGCard * card); //does this card have a pocket in the binder of its set?

    enum { TAB_BINDERS, TAB_TROPHIES, NB_TABS };
    static void openOn(int tab); //the tab to show when this screen opens. If not told, the one seen last
    int mPreload;
    virtual bool preloadStep();
    virtual void Start();
    virtual void End();
    virtual void Create() {}
    virtual void Destroy() {}
    virtual void Update(float dt);
    virtual void Render();
    virtual void ButtonPressed(int controllerId, int controlId);

private:
    Tip mTip; //the first time a new player is here
    enum { KIND_NEW, KIND_MINE, KIND_SET, KIND_FOILS };
    enum { SORT_NEWEST, SORT_FULLEST, SORT_NAME, NB_SORTS };
    enum { SHOW_ALL, SHOW_MISSING, SHOW_OWNED, NB_SHOWS };
    enum { RARITY_MYTHIC, RARITY_RARE, RARITY_UNCOMMON, RARITY_COMMON, NB_RARITIES };

    struct ShelfItem
    {
        int kind;
        int ref; //the number of the set, or of the player's binder
        int have, total, fresh;
        int haveBy[NB_RARITIES], totalBy[NB_RARITIES];
        float x, width;
        int row;
        string date;
    };

    static bool newestFirst(const ShelfItem& a, const ShelfItem& b);
    static bool fullestFirst(const ShelfItem& a, const ShelfItem& b);
    static bool byName(const ShelfItem& a, const ShelfItem& b);
    static bool closestFirst(const ShelfItem& a, const ShelfItem& b);
    void buildSetProgress();
    void moveProgress(int step);
    void renderSetProgress();
    void openTab();
    void changeTab(int direction);
    void renderTabs();
    void updateTrophies(float dt);
    void renderTrophies();
    bool mProgress; //the box is open
    void openProgress();
    void updateProgress();

    TrophyPage mTrophies;
    int mProgressSelection, mProgressFirst;
    int mPrintingCount, mPrintingOwned;
    vector<ShelfItem> mSetRows; //the first line is about all the cards of the player
    vector<std::pair<string, string> > mFacts; //what that line tells, counted when it is first shown
    void countFacts();
    void renderFacts();

    //the shelf
    void buildShelf();
    void payCompleteSets();
    void updateShelf(float dt);
    void renderShelf();
    void renderSpine(const ShelfItem& item, float x, float baseY, bool chosen);
    void shelfMenu();
    void selectOnShelf(int kind, int ref);

    //the open binder
    void openItem(const ShelfItem& item);
    void openPicker(int binder);
    void closeBinder();
    void applyShow(MTGCard * keep);
    void updatePages(float dt);
    void renderPages();
    void renderBigCard(MTGCard * card, bool closer);
    void turnPage(int direction);
    void leavePage();
    void pagesMenu();
    MTGCard * chosenCard() const;
    int pageCount() const;
    int owned(MTGCard * card) const;
    bool unlockedFoil(const MTGCard * card) const;
    int binderInk(MTGCard * card) const;

    void choose(int choice);
    void sprite(float fromX, float fromY, float width, float height, float x, float y, PIXEL_TYPE color, float scaleX = 1, float scaleY = 1);
    void startTyping();
    void typed(const string& name);
    void showMenu(const char * title);
    void say(const string& message);
    void renderBanner();
    void hint(JButton icon, const string& text);

    PlayerData * mPlayer;
    BinderData mData;
    bool mDirty;
    SimpleMenu * mMenu;
    int mChoice; //what was picked in the menu, done once the menu is closed
    JTexture * mUi; //the sheet of small pictures, fetched at each frame
    JTexture * mSymbols; //the symbols of the sets (binder_symbols.png), fetched at each frame the shelf is shown
    vector<short> mSymbolOf; //for each set, the place of its symbol in that sheet (binder_symbols.txt); -1: it has none
    string mTyped;
    string mBanner;
    float mBannerTime;
    float mTime;
    CoverArt mCoverArt; //the art in the windows of the player's binders
    BinderCover mCover;
    Personalize * mPersonalize;
    int mDressed; //the binder it is about
    void closePersonalize();
    void renderMine(const ShelfItem& item, float x, float bottom, bool chosen);
    float mHintX;

    vector<ShelfItem> mShelf;
    int mChosen;
    int mSort;
    float mRaise;
    int mRowsPerCase;
    int mShelfFrom;
    ShelfMotion mMotion;
    void moveShelf(int rows);

    bool mOpen;
    int mOpenKind, mOpenRef;
    int mPickFor; //the binder cards are being picked for, or -1
    string mTitle;
    vector<MTGCard *> mAll, mCards;
    int mHave; //how many of the cards of the open binder the player has
    int mShow, mPage, mSel;
    int mAsks[18]; //how many times the picture of each pocket was asked for
    float mAskedAt[18];
    int mWaiting; //pictures of the pockets asked for and not there yet
    int mWarm, mWarmAsked; //the next page is loaded ahead, one picture at a time
    float mWarmAt;
    int mNearFor; //the whole pictures of the cards around the chosen one are loaded ahead too
    bool mNearAsked[4];
    float mNearAt;
    void forgetAsked();
    void warmUp();
    float mTurn, mRest;
    int mTurnDirection;
    bool mCloser, mFoilPreview;
#ifdef PSP
    bool mFlyingTip;
#endif
    InspectTilt mTilt;
    float mPageTime;
    int mLastPageSound;
    JTexture * mBack, * mBackThumb; //what the PSP gives while a picture loads: the back of a card
    bool isPlaceholder(JQuad * quad) const;
};

#endif
