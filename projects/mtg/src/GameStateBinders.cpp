#include "PrecompiledHeader.h"
#include "MenuSound.h"
#include "TranslateKeys.h"
#include "Learning.h"

#include "GameStateBinders.h"
#include "FoilFinish.h"
#include "CardGui.h"
#include "GameApp.h"
#include "GameOptions.h"
#include "MTGCard.h"
#include "MTGDeck.h"
#include "PlayerData.h"
#include "Personalize.h"
#include "MenuSheet.h"
#include "Translate.h"
#include "WDataSrc.h"
#include "WFont.h"
#include "WResourceManager.h"

namespace
{
    int gTab = 0; //the tab seen last, while the game runs

    //The layout of the pictures binder_table.jpg and binder_shelf.jpg
    const float kPageX[2] = { 8, 164 };
    const float kPageY = 31, kPageWidth = 148;
    const float kPocketX = 4, kPocketY = 3, kPocketStepX = 48, kPocketStepY = 69;
    const float kCardWidth = 45, kCardHeight = 64;
    const float kShelfLeft = 14;
    const float kBigX = 399, kBigY = 130, kBigHeight = 200;
    const float kHintY = 257;

    const int kPerPage = 18;
    const int kThumbsPerFrame = 3; //pictures loaded in one frame: turning a page must never stall
    const float kTurnTime = 0.16f, kRestTime = 0.05f;

    enum
    {
        CHOICE_NONE = 0, CHOICE_SHOW_ALL = 10, CHOICE_SHOW_MISSING, CHOICE_SHOW_OWNED,
        CHOICE_ADD = 20, CHOICE_EARLIER, CHOICE_LATER, CHOICE_TAKE_OUT, CHOICE_PERSONALIZE, CHOICE_DELETE,
        CHOICE_NEW = 30, CHOICE_SORT = 31, CHOICE_LOOK = 32, CHOICE_PROGRESS = 33, CHOICE_DELETE_YES = 40, CHOICE_LOOK_FIRST = 50, CHOICE_BINDER = 100
    };

    /**
     * The looks of the binders. Each has its own three pictures: binder_shelf<suffix>.jpg, binder_table<suffix>.jpg
     * and binder_ui<suffix>.png. The backs of the binders are pale in the picture and dyed here.
     */
    enum
    {
        GAUGE_STRIP, //a strip of brass that fills up
        GAUGE_BANDS //five raised bands: one more is gilded for every quarter of the set
    };
    struct Look
    {
        const char * name;
        const char * suffix;
        int gauge; //how the back of a set shows how much of it the player has
        int nbDyes;
        int dyes[7][3];
        const char * dyeNames[7];
        int ink[3];  //of the writing on the back of the binder of a set. Never dark: the letters of the font have a dark outline
        float symbolY, symbolSize; //where the symbol of the set is pressed into the back (its middle, from the top), and how large
    };
    const Look kLooks[] = {
        { "Dyed leather", "", GAUGE_STRIP, 7, { { 150, 52, 40 }, { 58, 82, 132 }, { 60, 104, 66 }, { 158, 108, 56 }, { 104, 66, 120 }, { 84, 84, 92 }, { 150, 128, 62 } },
            { "Red", "Blue", "Green", "Tan", "Purple", "Grey", "Gold" },
            { 236, 210, 150 }, 40, 1 },
        { "Old library", "_2", GAUGE_BANDS, 6, { { 106, 38, 32 }, { 118, 78, 44 }, { 46, 66, 50 }, { 44, 54, 78 }, { 140, 108, 70 }, { 70, 52, 42 }, { 0, 0, 0 } },
            { "Dark red", "Brown", "Green", "Blue", "Tan", "Dark brown", "" },
            { 226, 190, 112 }, 40, 1 },
        { "Black binders", "_3", GAUGE_STRIP, 3, { { 58, 58, 62 }, { 46, 48, 54 }, { 66, 62, 60 }, { 0, 0, 0 }, { 0, 0, 0 }, { 0, 0, 0 }, { 0, 0, 0 } },
            { "Black", "Cold black", "Warm black", "", "", "", "" },
            { 224, 226, 232 }, 40, 1 },
        { "Archive cloth", "_4", GAUGE_STRIP, 5, { { 92, 104, 116 }, { 108, 110, 82 }, { 152, 122, 74 }, { 134, 82, 66 }, { 116, 112, 104 }, { 0, 0, 0 }, { 0, 0, 0 } },
            { "Blue", "Olive", "Sand", "Brick", "Grey", "", "" },
            { 240, 220, 168 }, 50, 0.72f },
    };
    const int kNbLooks = sizeof(kLooks) / sizeof(kLooks[0]);

    const Look& lookOf(const BinderData& data)
    {
        return kLooks[data.look >= 0 && data.look < kNbLooks ? data.look : 0];
    }

    /** "Personalize" for a binder: it has no box */
    class PersonalizeBinder: public Personalize
    {
    public:
        PersonalizeBinder(Binder& binder, int place, const Look& look, BinderCover& cover) :
            Personalize(binder.name), mBinder(binder), mPlace(place), mColour(binder.color % look.nbDyes), mLook(look), mCover(cover)
        {
            for (size_t i = 0; i < binder.cards.size(); ++i)
                if (MTGCollection()->getCardById(binder.cards[i]))
                    mPictures.push_back(binder.cards[i]);
            mCard = binder.picture;
        }

    protected:
        virtual bool has(int line) const { return line != BOX; }
        virtual bool canUse(int line) const { return line != PICTURE || mPictures.size(); }

        virtual string value(int line) const
        {
            if (line == COLOUR) return _(mLook.dyeNames[mColour]);
            if (line != PICTURE) return mName;
            const string card = nameOfCard(shownCard());
            return card.empty() ? _("None") : card;
        }

        virtual string about(int line) const
        {
            if (line == COLOUR) return _("The colour of the leather.");
            if (line != PICTURE) return _("The name of the binder.");
            if (mCard) return _("Chosen by you. It stays, even if the card leaves the binder.");
            return mPictures.empty() ? _("There are no cards in this binder yet.") : _("Automatic: the first card of the binder.");
        }

        virtual void step(int, int by) { mColour = (mColour + by + mLook.nbDyes) % mLook.nbDyes; }
        virtual void automatic() { mColour = mPlace % mLook.nbDyes; } //what a new binder gets
        virtual string proper(const string& typed) const { return BinderData::properName(typed); }

        virtual void renderPreview(bool ask)
        {
            const float x = MenuSheet::kInfoX + (MenuSheet::kInfoWidth - BinderCover::widthOf(BinderCover::BIG)) / 2;
            const float y = MenuSheet::kTop + (MenuSheet::kHeight - BinderCover::heightOf(BinderCover::BIG)) / 2;
            const int card = shownCard();
            mCover.render(mName, mLook.dyes[mColour], card ? MTGCollection()->getCardById(card) : NULL, x, y, BinderCover::BIG, true, mArt, ask, true);
        }

        virtual void store()
        {
            mBinder.name = mName;
            if (mBinder.color % mLook.nbDyes != mColour) mBinder.color = mColour; //it may stand for another one in another look
            mBinder.picture = mCard;
        }

    private:
        Binder& mBinder;
        int mPlace, mColour;
        const Look& mLook;
        BinderCover& mCover;
    };

    const int kNbPageSounds = 6; //page_turn.wav, page_turn_2.wav ... page_turn_6.wav
    const float kNameDelay = 0.6f; //a pocket shows the name of its card if the picture is still not there after this long
    const int kMaxWaiting = 5; //the loader of the PSP forgets the oldest requests when more than 7 wait
    const float kGiveUp = 1.0f; //a picture that did not come after this long is not waited for

    float clamp01(float value)
    {
        return value < 0 ? 0 : (value > 1 ? 1 : value);
    }

    float easeOut(float t)
    {
        t = 1 - clamp01(t);
        return 1 - t * t * t;
    }

    PIXEL_TYPE gold(int alpha = 255)
    {
        return SCREEN_COLOR(alpha, 242, 208, 122);
    }

    PIXEL_TYPE pale(int alpha = 255)
    {
        return SCREEN_COLOR(alpha, 196, 186, 164);
    }

    void write(const string& text, float x, float y, float scale, PIXEL_TYPE color, int align = JGETEXT_LEFT, float maxWidth = 0)
    {
        WFont * font = WResourceManager::Instance()->GetWFont(Fonts::MAIN_FONT);
        font->SetScale(scale);
        if (maxWidth > 0)
        {
            float width = font->GetStringWidth(text.c_str());
            if (width > maxWidth) font->SetScale(scale * maxWidth / width);
        }
        font->SetColor(color);
        font->DrawString(text.c_str(), x, y, align);
        font->SetScale(1);
        font->SetColor(SCREEN_COLOR(255, 255, 255, 255));
    }

    void bar(float x, float y, float width, float height, int have, int total)
    {
        JRenderer * r = JRenderer::GetInstance();
        r->FillRect(x, y, width, height, SCREEN_COLOR(170, 10, 8, 6));
        if (have > 0 && total > 0)
            r->FillRect(x, y, std::max(1.5f, width * have / total), height, gold());
    }

    int rarityOf(MTGCard * card)
    {
        switch (card->getRarity())
        {
        case Constants::RARITY_M: return 0;
        case Constants::RARITY_R:
        case Constants::RARITY_S: return 1;
        case Constants::RARITY_U: return 2;
        default: return 3;
        }
    }

    bool inBinders(MTGCard * card)
    {
        return card && card->data && card->getRarity() != Constants::RARITY_T && card->getMTGId() > 0;
    }

    class BinderMenu: public SimpleMenu
    {
    public:
        BinderMenu(JGuiListener * listener, const char * title) :
            SimpleMenu(JGE::GetInstance(), WResourceManager::Instance(), -160, listener, Fonts::MENU_FONT, SCREEN_WIDTH_F / 2, SCREEN_HEIGHT_F / 2 - 60, title)
        {
        }
    };

    string setName(int setId)
    {
        MTGSetInfo * info = setlist.getInfo(setId);
        return info ? info->getName() : setlist[setId];
    }
}

bool GameStateBinders::holds(MTGCard * card)
{
    return inBinders(card);
}

GameStateBinders::Cover GameStateBinders::coverOf(int setId)
{
    BinderData data;
    data.load();
    const Look& look = lookOf(data);
    Cover cover;
    cover.sheet = string("binder_ui") + look.suffix + ".png";
    const int * dye = look.dyes[(std::max(0, setId) * 11 + 3) % look.nbDyes]; //as on the shelf
    for (int i = 0; i < 3; ++i)
    {
        cover.dye[i] = dye[i];
        cover.ink[i] = look.ink[i];
    }
    cover.symbol = -1;
    MTGSetInfo * info = setlist.getInfo(setId);
    string codes;
    if (info && JFileSystem::GetInstance()->readIntoString(WResourceManager::Instance()->graphicsFile("binder_symbols.txt"), codes))
    {
        std::stringstream lines(codes);
        string code;
        for (int place = 0; std::getline(lines, code); ++place)
        {
            if (code.size() && code[code.size() - 1] == '\r') code.erase(code.size() - 1);
            if (code.size() && code == info->id)
            {
                cover.symbol = place;
                break;
            }
        }
    }
    return cover;
}

GameStateBinders::GameStateBinders(GameApp* parent) :
    GameState(parent, "binders"), mProgress(false), mProgressSelection(0), mProgressFirst(0),
    mPrintingCount(0), mPrintingOwned(0), mPlayer(NULL), mDirty(false), mMenu(NULL), mChoice(CHOICE_NONE), mUi(NULL), mSymbols(NULL), mBannerTime(0),
    mTime(0), mCoverArt(true), mPersonalize(NULL), mHintX(0), mChosen(0), mSort(SORT_NEWEST), mRaise(0), mRowsPerCase(2), mShelfFrom(0), mOpen(false), mOpenKind(KIND_SET), mOpenRef(0),
    mPickFor(-1), mHave(0), mShow(SHOW_ALL), mPage(0), mSel(0), mWaiting(0), mWarm(0), mWarmAsked(-1), mWarmAt(0), mNearFor(-1), mNearAt(0), mTurn(1), mRest(0), mTurnDirection(1), mCloser(false), mFoilPreview(true),
    mPageTime(0), mLastPageSound(-1), mBack(NULL), mBackThumb(NULL)
{
    mPreload = 0;
    forgetAsked();
}

GameStateBinders::~GameStateBinders()
{
    End();
}

//The three pictures of the shelf, one per frame of the fade that leads here
bool GameStateBinders::preloadStep()
{
    if (mPreload == 0)
        mData.load();
    const string suffix = lookOf(mData).suffix;
    WResourceManager * resources = WResourceManager::Instance();
    switch (mPreload++)
    {
    case 1: resources->RetrieveTempQuad("binder_shelf" + suffix + ".jpg", TEXTURE_SUB_5551); break;
    case 2: resources->RetrieveTempQuad("binder_ui" + suffix + ".png"); break;
    case 3: resources->RetrieveTempQuad("binder_symbols.png"); break;
    case 4: resources->RetrieveTempQuad("binder_special.png"); break;
    case 5: if (mData.binders.size()) resources->RetrieveTempQuad("binder_mine.png"); break;
    case 6: if (mData.binders.size()) resources->RetrieveTempQuad("binder_letters.png"); break;
    }
    return mPreload < 7;
}

void GameStateBinders::Start()
{
    mPreload = 0;
    JRenderer::GetInstance()->EnableVSync(true);
    mPlayer = NEW PlayerData(MTGCollection());
    mData.load();
    mDirty = false;
    mOpen = false;
    mPickFor = -1;
    mCloser = false;
#ifdef PSP
    mFlyingTip = false;
#endif
    mBannerTime = 0;
    mCoverArt.wait(0.3f); //the shelf comes first, the art of the covers a moment later
    mRowsPerCase = options[Options::SINGLESHELF].number ? 1 : 2;
    if (mSymbolOf.empty())
    {
        //which symbol of the sheet belongs to which set: the codes of the sets, in the order of the sheet
        mSymbolOf.assign(setlist.size(), -1);
        string codes;
        if (JFileSystem::GetInstance()->readIntoString(WResourceManager::Instance()->graphicsFile("binder_symbols.txt"), codes))
        {
            std::stringstream lines(codes);
            string code;
            for (short place = 0; std::getline(lines, code); ++place)
            {
                if (code.size() && code[code.size() - 1] == '\r') code.erase(code.size() - 1);
                int id = code.size() ? setlist.findSet(code) : -1;
                if (id >= 0 && id < (int) mSymbolOf.size()) mSymbolOf[id] = place;
            }
        }
    }
    mCover.load();
    buildShelf();
    //the first binder of a set is a better welcome than the empty place for a new one
    for (size_t i = 0; i < mShelf.size(); ++i)
        if (mShelf[i].kind == KIND_SET)
        {
            mChosen = (int) i;
            break;
        }
    openTab();
    payCompleteSets();
}

void GameStateBinders::End()
{
    if (mPlayer) JRenderer::GetInstance()->EnableVSync(false);
    if (gTab == TAB_TROPHIES && mPlayer) mTrophies.leave();
    if (mPersonalize) closePersonalize();
    if (mDirty) mData.save();
    mDirty = false;
    SAFE_DELETE(mMenu);
    SAFE_DELETE(mPlayer);
    mCoverArt.forget();
    mShelf.clear();
    mSetRows.clear();
    mAll.clear();
    mCards.clear();
}

bool GameStateBinders::isPlaceholder(JQuad * quad) const
{
    return !quad || quad->mTex == mBack || quad->mTex == mBackThumb;
}

void GameStateBinders::forgetAsked()
{
    for (int i = 0; i < kPerPage; ++i)
    {
        mAsks[i] = 0;
        mAskedAt[i] = 0;
    }
    mWarm = 0;
    mWarmAsked = -1;
    mNearFor = -1;
}

int GameStateBinders::owned(MTGCard * card) const
{
    if (!card || !mPlayer || !mPlayer->collection) return 0;
    map<int, int>::const_iterator it = mPlayer->collection->cards.find(card->getMTGId());
    return it == mPlayer->collection->cards.end() ? 0 : std::max(0, it->second);
}

bool GameStateBinders::unlockedFoil(const MTGCard * card) const
{
    return card && mPlayer->collection && mPlayer->collection->foilPrintings.count(card->getMTGId());
}

// ---------------------------------------------------------------------------------------------- the shelf

bool GameStateBinders::newestFirst(const ShelfItem& a, const ShelfItem& b)
{
    if ((a.have > 0) != (b.have > 0)) return a.have > 0;
    if (a.date != b.date) return a.date > b.date;
    return a.ref < b.ref;
}

bool GameStateBinders::fullestFirst(const ShelfItem& a, const ShelfItem& b)
{
    //compares have / total without dividing
    long long left = (long long) a.have * b.total, right = (long long) b.have * a.total;
    if (left != right) return left > right;
    return newestFirst(a, b);
}

bool GameStateBinders::byName(const ShelfItem& a, const ShelfItem& b)
{
    if ((a.have > 0) != (b.have > 0)) return a.have > 0;
    return setName(a.ref) < setName(b.ref);
}

bool GameStateBinders::closestFirst(const ShelfItem& a, const ShelfItem& b)
{
    // In-progress sets first, then completed sets, then sets with no cards.
    const int aGroup = !a.have ? 2 : a.have == a.total ? 1 : 0;
    const int bGroup = !b.have ? 2 : b.have == b.total ? 1 : 0;
    if (aGroup != bGroup) return aGroup < bGroup;
    if (aGroup == 0 && a.total - a.have != b.total - b.have)
        return a.total - a.have < b.total - b.have;
    return byName(a, b);
}

// ---------------------------------------------------------------------------------------------- the tabs

void GameStateBinders::openOn(int tab)
{
    gTab = tab;
}

void GameStateBinders::openTab()
{
    mProgress = false;
    if (gTab == TAB_TROPHIES)
    {
        int complete = 0, sets = 0;
        for (size_t i = 0; i < mShelf.size(); ++i)
        {
            if (mShelf[i].kind != KIND_SET) continue;
            ++sets;
            if (mShelf[i].have >= mShelf[i].total) ++complete;
        }
        mTrophies.open(mPlayer, complete, sets);
    }
}

void GameStateBinders::changeTab(int direction)
{
    if (gTab == TAB_TROPHIES)
        mTrophies.leave();
    gTab = (gTab + direction + NB_TABS) % NB_TABS;
    MenuSound::play(MenuSound::TAB);
    openTab();
}

void GameStateBinders::renderTabs()
{
    static const char * const names[NB_TABS] = { "Binders", "Trophies" };
    MenuSheet::tabs(_("Collection"), names, NB_TABS, gTab, true);
}

void GameStateBinders::buildSetProgress()
{
    const int chosen = mSetRows.empty() ? -1 : mSetRows[mProgressSelection].ref;
    mSetRows.clear();
    mFacts.clear();
    mPrintingOwned = mPrintingCount = 0;
    for (size_t i = 0; i < mShelf.size(); ++i)
    {
        const ShelfItem& item = mShelf[i];
        if (item.kind != KIND_SET) continue;
        mSetRows.push_back(item);
        mPrintingOwned += item.have;
        mPrintingCount += item.total;
    }
    std::stable_sort(mSetRows.begin(), mSetRows.end(), closestFirst);
    ShelfItem cards = ShelfItem();
    cards.kind = KIND_MINE;
    cards.ref = -1;
    mSetRows.insert(mSetRows.begin(), cards);
    mProgressSelection = mProgressFirst = 0;
    moveProgress(1);
    for (size_t i = 1; i < mSetRows.size(); ++i)
        if (mSetRows[i].ref == chosen)
            moveProgress((int) i - mProgressSelection);
}

void GameStateBinders::moveProgress(int step)
{
    mProgressSelection = std::max(0, std::min((int) mSetRows.size() - 1, mProgressSelection + step));
    mProgressFirst = std::max(mProgressSelection - MenuSheet::kRows + 1, std::min(mProgressFirst, mProgressSelection));
}

void GameStateBinders::openProgress()
{
    if (mSetRows.empty())
        buildSetProgress();
    mProgress = true;
    MenuSound::play(MenuSound::OPEN);
}

void GameStateBinders::updateProgress()
{
    JButton key;
    while ((key = mEngine->ReadButton()))
    {
        if (key == JGE_BTN_SEC || key == JGE_BTN_MENU)
        {
            MenuSound::play(MenuSound::BACK);
            mProgress = false;
            return;
        }
        if (mSetRows.empty())
            continue;
        const int before = mProgressSelection;
        if (key == JGE_BTN_UP || key == JGE_BTN_DOWN)
        {
            //round at the ends, as every list
            const int count = (int) mSetRows.size(), step = key == JGE_BTN_DOWN ? 1 : -1;
            moveProgress((mProgressSelection + step + count) % count - mProgressSelection);
        }
        else if (key == JGE_BTN_LEFT || key == JGE_BTN_RIGHT)
            moveProgress(key == JGE_BTN_RIGHT ? MenuSheet::kRows : -MenuSheet::kRows);
        else if (key == JGE_BTN_OK)
        {
            const ShelfItem set = mSetRows[mProgressSelection];
            if (set.kind != KIND_SET) continue;
            MenuSound::play(MenuSound::OPEN);
            openItem(set); //closing the binder comes back to the box
            if (set.have < set.total)
            {
                mShow = SHOW_MISSING;
                applyShow(NULL);
            }
            return;
        }
        MenuSound::moved(before, mProgressSelection);
    }
}

void GameStateBinders::updateTrophies(float dt)
{
    mTrophies.update(dt, JGE_BTN_NONE);
    JButton key;
    while ((key = mEngine->ReadButton()))
    {
        if (key == JGE_BTN_SEC || key == JGE_BTN_MENU)
        {
            MenuSound::play(MenuSound::BACK);
            mParent->DoTransition(TRANSITION_FADE, GAME_STATE_MENU);
            return;
        }
        if (key == JGE_BTN_PREV || key == JGE_BTN_NEXT)
        {
            changeTab(key == JGE_BTN_NEXT ? 1 : -1);
            return;
        }
        mTrophies.update(0, key);
    }
}

void GameStateBinders::renderTrophies()
{
    //the bookcase of the binders, with two shelves
    JRenderer * r = JRenderer::GetInstance();
    JQuadPtr background = WResourceManager::Instance()->RetrieveTempQuad(string("binder_shelf") + lookOf(mData).suffix + ".jpg", TEXTURE_SUB_5551);
    if (background.get())
        r->RenderQuad(background.get(), 0, 0, 0, SCREEN_WIDTH_F / background->mWidth, SCREEN_HEIGHT_F / background->mHeight);
    else
        r->FillRect(0, 0, SCREEN_WIDTH_F, SCREEN_HEIGHT_F, SCREEN_COLOR(255, 20, 14, 10));
    mTrophies.render(background.get());
    renderTabs();
    mHintX = 12;
    hint(JGE_BTN_SEC, _("Back"));
    write(mTrophies.footer(), SCREEN_WIDTH_F - 14, kHintY, 0.85f, pale(200), JGETEXT_RIGHT, 220);
}

void GameStateBinders::countFacts()
{
    MTGDeck * collection = mPlayer->collection;
    int copies = 0, different = 0, most = 0, favourite = -1;
    MTGCard * strongest = NULL, * repeated = NULL;
    vector<int> bySet(setlist.size(), 0);
    for (map<int, int>::iterator it = collection->cards.begin(); it != collection->cards.end(); ++it)
    {
        MTGCard * card = it->second > 0 ? MTGCollection()->getCardById(it->first) : NULL;
        if (!card || !card->data)
            continue;
        copies += it->second;
        if (inBinders(card))
            ++different;
        if (card->setId >= 0 && card->setId < (int) bySet.size())
        {
            bySet[card->setId] += it->second;
            if (favourite < 0 || bySet[card->setId] > bySet[favourite])
                favourite = card->setId;
        }
        if (!card->data->isLand() && it->second > most)
        {
            most = it->second;
            repeated = card;
        }
        if (card->data->isCreature() && (!strongest || card->data->getPower() > strongest->data->getPower()))
            strongest = card;
    }
    int sets = 0;
    for (int i = 0; i < setlist.size(); ++i)
        if (options[Options::optionSet(i)].number)
            ++sets;

    char text[64];
    snprintf(text, sizeof(text), "%i", copies);
    mFacts.push_back(std::make_pair(_("Cards"), string(text)));
    snprintf(text, sizeof(text), "%i", different);
    mFacts.push_back(std::make_pair(_("Different cards"), string(text)));
    snprintf(text, sizeof(text), "$%i", collection->totalPrice());
    mFacts.push_back(std::make_pair(_("Value"), string(text)));
    snprintf(text, sizeof(text), "%i / %i", sets, setlist.size());
    mFacts.push_back(std::make_pair(_("Sets unlocked"), string(text)));
    if (favourite >= 0)
        mFacts.push_back(std::make_pair(_("Favorite set"), setName(favourite)));
    if (repeated)
    {
        snprintf(text, sizeof(text), "%i x ", most);
        mFacts.push_back(std::make_pair(_("Most copies"), text + repeated->data->getName()));
    }
    if (strongest)
        mFacts.push_back(std::make_pair(_("Most powerful"), strongest->data->getName()));
}

void GameStateBinders::renderFacts()
{
    if (mFacts.empty())
        countFacts();
    const float left = MenuSheet::kInfoX + 12, right = MenuSheet::kInfoX + MenuSheet::kInfoWidth - 12;
    float y = MenuSheet::info(_("Your cards"), "", "");
    for (size_t i = 0; i < mFacts.size(); ++i, y += 17)
    {
        write(mFacts[i].first, left, y, 1.05f, PanelLook::grey(), JGETEXT_LEFT, 96);
        write(mFacts[i].second, right, y, 1.05f, PanelLook::white(), JGETEXT_RIGHT, 122);
    }
}

void GameStateBinders::renderSetProgress()
{
    //one box over the shelf: the sets on the left, the chosen one on the right
    char text[96];
    JRenderer * r = JRenderer::GetInstance();
    r->FillRect(0, 0, SCREEN_WIDTH_F, SCREEN_HEIGHT_F, SCREEN_COLOR(150, 0, 0, 0));
    SimpleMenu::RenderPanel(MenuSheet::kLeft, 14, SCREEN_WIDTH_F - 2 * MenuSheet::kLeft, 228);
    WFont * gothic = WResourceManager::Instance()->GetWFont(Fonts::OPTION_FONT);
    gothic->SetScale(DEFAULT_MAIN_FONT_SCALE);
    gothic->SetColor(PanelLook::gold());
    gothic->DrawString(_("Set progress").c_str(), MenuSheet::kLeft + 14, 22);
    r->FillRect(MenuSheet::kLeft + 12, 41, SCREEN_WIDTH_F - 2 * MenuSheet::kLeft - 24, 1, SCREEN_COLOR(160, 92, 84, 66));
    r->FillRect(MenuSheet::kInfoX - 3, 48, 1, 184, SCREEN_COLOR(160, 92, 84, 66));
    MenuSheet::Hints hints;
    if (mSetRows.size() && mSetRows[mProgressSelection].kind == KIND_SET)
        hints.add(JGE_BTN_OK, _("Open binder"));
    hints.back(_("Back"));
    if (mSetRows.empty())
    {
        MenuSheet::info(_("No sets available"), "", "");
        return;
    }
    MenuSheet::highlight(MenuSheet::rowY(mProgressSelection - mProgressFirst));
    for (int i = mProgressFirst; i < (int) mSetRows.size() && i < mProgressFirst + MenuSheet::kRows; ++i)
    {
        const ShelfItem& set = mSetRows[i];
        *text = 0;
        if (set.kind == KIND_SET)
            snprintf(text, sizeof(text), "%i%%", set.total ? set.have * 100 / set.total : 0);
        MenuSheet::row(set.kind == KIND_SET ? setName(set.ref) : _("Your cards"), MenuSheet::rowY(i - mProgressFirst), i == mProgressSelection, text);
    }
    MenuSheet::scrollbar(mProgressFirst, (int) mSetRows.size());

    const ShelfItem& set = mSetRows[mProgressSelection];
    if (set.kind != KIND_SET)
    {
        renderFacts();
        return;
    }
    const float left = MenuSheet::kInfoX + 12, width = MenuSheet::kInfoWidth - 24, right = left + width;
    snprintf(text, sizeof(text), _("%i of %i cards").c_str(), set.have, set.total);
    float y = MenuSheet::info(setName(set.ref), text, "");
    bar(left, y, width, 5, set.have, set.total);
    y += 13;
    if (set.have == set.total)
        write(_("Complete"), left, y, 1.1f, gold());
    else
    {
        snprintf(text, sizeof(text), _("%i missing").c_str(), set.total - set.have);
        write(text, left, y, 1.1f, PanelLook::white());
    }
    y += 22;
    const char * const names[NB_RARITIES] = { "Mythic", "Rare", "Uncommon", "Common" };
    for (int i = 0; i < NB_RARITIES; ++i)
    {
        if (!set.totalBy[i]) continue;
        write(_(names[i]), left, y, 1, PanelLook::grey());
        bar(left + 74, y + 5, 78, 3, set.haveBy[i], set.totalBy[i]);
        snprintf(text, sizeof(text), "%i / %i", set.haveBy[i], set.totalBy[i]);
        write(text, right, y, 1, PanelLook::white(), JGETEXT_RIGHT);
        y += 16;
    }
    const float foot = MenuSheet::kTop + MenuSheet::kHeight - 20;
    write(_("All sets"), left, foot, 1, PanelLook::grey());
    snprintf(text, sizeof(text), "%i / %i   %.1f%%", mPrintingOwned, mPrintingCount, mPrintingCount ? 100.0 * mPrintingOwned / mPrintingCount : 0.0);
    write(text, right, foot, 1, gold(), JGETEXT_RIGHT);
}

void GameStateBinders::buildShelf()
{
    mMotion.stop();
    mShelf.clear();
    ShelfItem blank;
    blank.kind = KIND_NEW;
    blank.ref = blank.have = blank.total = blank.fresh = 0;
    blank.x = blank.width = 0;
    blank.row = 0;
    for (int i = 0; i < NB_RARITIES; ++i)
        blank.haveBy[i] = blank.totalBy[i] = 0;

    //one pass over all the cards of the game counts every set
    vector<ShelfItem> sets(setlist.size(), blank);
    MTGAllCards * all = MTGCollection();
    for (map<int, MTGCard *>::iterator it = all->collection.begin(); it != all->collection.end(); ++it)
    {
        MTGCard * card = it->second;
        if (!inBinders(card) || card->setId < 0 || card->setId >= (int) sets.size()) continue;
        ShelfItem& item = sets[card->setId];
        int rarity = rarityOf(card);
        ++item.total;
        ++item.totalBy[rarity];
        if (owned(card))
        {
            ++item.have;
            ++item.haveBy[rarity];
        }
    }
    for (size_t i = 0; i < mData.newCards.size(); ++i)
    {
        MTGCard * card = all->getCardById(mData.newCards[i]);
        if (card && card->setId >= 0 && card->setId < (int) sets.size() && owned(card)) ++sets[card->setId].fresh;
    }

    vector<ShelfItem> started;
    for (size_t i = 0; i < sets.size(); ++i)
    {
        if (!sets[i].total) continue;
        sets[i].kind = KIND_SET;
        sets[i].ref = (int) i;
        MTGSetInfo * info = setlist.getInfo((int) i);
        if (info) sets[i].date = info->getDate();
        started.push_back(sets[i]);
    }
    std::sort(started.begin(), started.end(), mSort == SORT_FULLEST ? fullestFirst : (mSort == SORT_NAME ? byName : newestFirst));

    for (size_t i = 0; i < mData.binders.size(); ++i)
    {
        ShelfItem item = blank;
        item.kind = KIND_MINE;
        item.ref = (int) i;
        item.have = item.total = (int) mData.binders[i].cards.size();
        item.width = mRowsPerCase == 2 ? 56 : 92;
        mShelf.push_back(item);
    }
    if (mData.binders.size() < BinderData::kMaxBinders)
    {
        blank.width = 26;
        mShelf.push_back(blank);
    }
    ShelfItem foils = blank;
    foils.kind = KIND_FOILS;
    foils.width = mRowsPerCase == 2 ? 56 : 92;
    const std::set<int>& printings = mPlayer->collection->foilPrintings;
    for (std::set<int>::const_iterator it = printings.begin(); it != printings.end(); ++it)
        if (inBinders(all->getCardById(*it))) ++foils.total;
    mShelf.push_back(foils);
    for (size_t i = 0; i < started.size(); ++i)
    {
        started[i].width = 22;
        mShelf.push_back(started[i]);
    }

    float x = 0;
    int row = 0;
    for (size_t i = 0; i < mShelf.size(); ++i)
    {
        ShelfItem& item = mShelf[i];
        if (x + item.width > SCREEN_WIDTH_F - 2 * kShelfLeft)
        {
            x = 0;
            ++row;
        }
        item.row = row;
        item.x = x;
        x += item.width + (item.kind == KIND_FOILS ? 10 : 2);
    }
    if (mChosen >= (int) mShelf.size()) mChosen = (int) mShelf.size() - 1;
    if (mChosen < 0) mChosen = 0;
}

void GameStateBinders::selectOnShelf(int kind, int ref)
{
    for (size_t i = 0; i < mShelf.size(); ++i)
        if (mShelf[i].kind == kind && (kind == KIND_NEW || mShelf[i].ref == ref))
        {
            mChosen = (int) i;
            return;
        }
}

void GameStateBinders::payCompleteSets()
{
    int sets = 0, credits = 0, shown = 0, complete = 0;
    string last;
    for (size_t i = 0; i < mShelf.size(); ++i)
    {
        if (mShelf[i].kind != KIND_SET) continue;
        ++shown;
        if (mShelf[i].have >= mShelf[i].total) ++complete;
    }
    for (size_t i = 0; i < mShelf.size(); ++i)
    {
        const ShelfItem& item = mShelf[i];
        if (item.kind != KIND_SET || item.have < item.total || mData.isPaid(setlist[item.ref])) continue;
        mData.paidSets.push_back(setlist[item.ref]);
        credits += BinderData::rewardFor(item.total);
        last = setName(item.ref);
        ++sets;
    }
    //the last one: the final boss joins the opponents, and the shop sells the Dream Pack
    GameOptionAward * all = dynamic_cast<GameOptionAward*> (&options[Options::AWARD_ALLSETS]);
    const bool won = shown && complete == shown && all && all->giveAward();
    if (won)
    {
        say(_("Every set is complete! Urza awaits you, and the shop has the Dream Pack"));
        WResourceManager::Instance()->PlaySample("bonus.wav");
    }
    if (!sets) return;
    mPlayer->credits += credits;
    mPlayer->save();
    mData.save();
    if (won) return;
    char buffer[256];
    if (sets == 1)
        sprintf(buffer, _("%s is complete: +$%i").c_str(), last.c_str(), credits);
    else
        sprintf(buffer, _("%i sets are complete: +$%i").c_str(), sets, credits);
    say(buffer);
    WResourceManager::Instance()->PlaySample("card_rare.wav");
}

void GameStateBinders::moveShelf(int rows)
{
    if (mShelf.empty()) return;
    const ShelfItem& from = mShelf[mChosen];
    const int count = mShelf.back().row + 1;
    int row = from.row + rows;
    if (abs(rows) == 2)
    {
        // Preserve the row within the case, including an incomplete last case.
        const int cases = (count + 1) / 2;
        const int page = (from.row / 2 + rows / 2 + cases) % cases;
        row = std::min(count - 1, page * 2 + from.row % 2);
    }
    else
        row = (row + count) % count;
    float best = SCREEN_WIDTH_F;
    for (size_t i = 0; i < mShelf.size(); ++i)
    {
        const ShelfItem& item = mShelf[i];
        if (item.row != row) continue;
        const float distance = fabsf(item.x + item.width / 2 - from.x - from.width / 2);
        if (distance < best)
        {
            best = distance;
            mChosen = (int)i;
        }
    }
}

void GameStateBinders::updateShelf(float dt)
{
    mMotion.update(dt);
    JButton key;
    while ((key = mEngine->ReadButton()))
    {
        int before = mChosen;
        switch (key)
        {
        case JGE_BTN_LEFT:
            --mChosen;
            break;
        case JGE_BTN_RIGHT:
            ++mChosen;
            break;
        case JGE_BTN_UP:
            moveShelf(-1);
            break;
        case JGE_BTN_DOWN:
            moveShelf(1);
            break;
        case JGE_BTN_PREV:
        case JGE_BTN_NEXT:
            changeTab(key == JGE_BTN_NEXT ? 1 : -1);
            return;
        case JGE_BTN_OK:
            if (mShelf.empty()) break;
            if (mShelf[mChosen].kind == KIND_NEW)
                startTyping();
            else
            {
                MenuSound::play(MenuSound::OPEN);
                openItem(mShelf[mChosen]);
            }
            return;
        case JGE_BTN_PRI:
            shelfMenu();
            return;
        case JGE_BTN_CANCEL:
            MenuSound::play(MenuSound::CARD);
            choose(CHOICE_SORT);
            break;
        case JGE_BTN_SEC:
        case JGE_BTN_MENU:
            MenuSound::play(MenuSound::BACK);
            mParent->DoTransition(TRANSITION_FADE, GAME_STATE_MENU);
            return;
        default:
            break;
        }
        if (mChosen < 0) mChosen = (int)mShelf.size() - 1;
        if (mChosen >= (int)mShelf.size()) mChosen = 0;
        if (mChosen != before)
        {
            mRaise = 0;
            MenuSound::play(MenuSound::MOVE);
            // Never queue input behind the animation. A new press retargets immediately.
            mMotion.stop();
            if (key == JGE_BTN_UP || key == JGE_BTN_DOWN)
            {
                mShelfFrom = before;
                mMotion.start(key == JGE_BTN_DOWN ? 1 : -1);
            }
        }
    }

    mRaise = std::min(1.0f, mRaise + dt / 0.12f);

}

void GameStateBinders::renderSpine(const ShelfItem& item, float x, float kShelfY, bool chosen)
{
    JRenderer * r = JRenderer::GetInstance();
    WFont * font = WResourceManager::Instance()->GetWFont(Fonts::MAIN_FONT);
    const bool compact = mRowsPerCase == 2;
    float lift = chosen ? (compact ? 5 : 9) * easeOut(mRaise) : 0;
    int light = chosen ? 125 : 100;

    if (item.kind == KIND_SET)
    {
        bool started = item.have > 0;
        float tall = 0.86f + 0.14f * ((item.ref * 37) % 8) / 7.0f;
        if (compact) tall *= 0.53f;
        float top = kShelfY - 136 * tall - lift;
        const Look& look = lookOf(mData);
        const int * dye = look.dyes[(item.ref * 11 + 3) % look.nbDyes];
        int strength = started ? light : 46; //the binders that are still empty stay in the dark
        sprite(0, 0, 22, 136, x, top, SCREEN_COLOR(255, std::min(255, dye[0] * strength / 100), std::min(255, dye[1] * strength / 100),
            std::min(255, dye[2] * strength / 100)), 1, tall);

        const string code = setlist[item.ref];
        int dim = started ? 100 : 50, paper = started ? std::min(255, 230 * light / 100) : 105;
        PIXEL_TYPE ink = SCREEN_COLOR(255, look.ink[0] * dim / 100, look.ink[1] * dim / 100, look.ink[2] * dim / 100);
        //what is not dyed: a label, lines of gold... (nothing at all in some looks)
        sprite(100, 0, 22, 136, x, top, SCREEN_COLOR(255, paper, paper, paper), 1, tall);
        int place = item.ref < (int) mSymbolOf.size() ? mSymbolOf[item.ref] : -1;
        if (mSymbols && place >= 0)
        {
            //the symbol of the set, pressed into the back and gilded: the shadow of the edge of the hollow, then the leaf
            JQuad stamp(mSymbols, (float) ((place % 28) * 18), (float) ((place / 28) * 18), 18, 18);
            float size = look.symbolSize, left = x + 11 - 9 * size, up = top + look.symbolY * tall - 9 * size;
            stamp.SetColor(SCREEN_COLOR(started ? 170 : 110, 0, 0, 0));
            r->RenderQuad(&stamp, left - 0.8f, up - 0.8f, 0, size, size);
            int shine = started ? light : 46;
            stamp.SetColor(SCREEN_COLOR(255, std::min(255, look.ink[0] * shine / 100), std::min(255, look.ink[1] * shine / 100), std::min(255, look.ink[2] * shine / 100)));
            r->RenderQuad(&stamp, left, up, 0, size, size);
        }
        else
        {
            //a set the sheet does not know: its letters
            font->SetScale(0.8f);
            font->SetColor(ink);
            for (size_t i = 0; i < code.size() && i < 6; ++i)
                font->DrawString(code.substr(i, 1).c_str(), x + 11, top + 22 * tall + i * 10 * tall, JGETEXT_CENTER);
            font->SetScale(1);
        }

        if (started && look.gauge == GAUGE_STRIP)
        {
            //a strip of brass that fills up with the set
            float height = compact ? 13 : 24, bottom = kShelfY - lift - (compact ? 7 : 14);
            r->FillRect(x + 9, bottom - height, 4, height, SCREEN_COLOR(150, 12, 9, 6));
            float filled = std::max(1.5f, height * item.have / item.total);
            r->FillRect(x + 10, bottom - filled, 2, filled, gold());
            if (item.have >= item.total) sprite(132, 144, 16, 16, x + 3, top + 3, SCREEN_COLOR(255, 255, 255, 255));
        }
        else if (started)
        {
            bool complete = item.have >= item.total;
            PIXEL_TYPE leaf = SCREEN_COLOR(255, paper, paper, paper);
            //the first card gilds the lowest band, each quarter of the set one more, the whole set the last one
            int gilded = complete ? 5 : 1 + item.have * 4 / item.total;
            for (int i = 0; i < gilded; ++i)
                sprite(76, 222, 22, 4, x, top + (124 - 8 * i - 1.6f) * tall, leaf, 1, tall);
            //the ornament pressed into the leather above the title is gilded once the set is complete
            if (complete) sprite(100, 220, 14, 14, x + 4, top + 4 * tall, leaf, 1, tall);
        }
    }
    else if (item.kind == KIND_MINE)
    {
        renderMine(item, x, kShelfY - lift, chosen);
    }
    else if (item.kind == KIND_FOILS)
    {
        // Five gems in the colors of mana around a gold star. The sheet holds the cover for
        // each size of shelf, its gold alone in white, and a soft round light.
        const float height = compact ? 75 : 123, scale = height / 75;
        const float top = kShelfY - height - lift;
        JQuadPtr sheet = WResourceManager::Instance()->RetrieveTempQuad("binder_special.png");
        if (!sheet.get())
        {
            sprite(126, 0, 88, 124, x, top, SCREEN_COLOR(255, 62, 34, 24), item.width / 88, height / 124);
            return;
        }
        JQuad cover(sheet->mTex, compact ? 95.f : 1.f, 1, item.width, height);
        const int shade = chosen ? 255 : 215;
        cover.SetColor(SCREEN_COLOR(255, shade, shade, shade));
        r->RenderQuad(&cover, x, top);

        if (chosen && !options[Options::NOFOILEFFECTS].number)
        {
            r->SetTexBlend(BLEND_SRC_ALPHA, BLEND_ONE);
            // A light passes over the gold, slanted: thin strips of it, brighter near the middle of the light.
            const float kStrip = 4, middle = 28 + 60 * sinf(mTime * 1.3f);
            for (float at = 0; at < 56; at += kStrip)
            {
                JQuad strip(sheet->mTex, 153 + at, 1, kStrip, 75);
                for (int i = 0; i < 4; ++i) // top left, bottom left, top right, bottom right
                {
                    const float d = (at + (i > 1 ? kStrip : 0) + (i % 2 ? 14 : -14) - middle) / 12;
                    const PIXEL_TYPE color = SCREEN_COLOR((int)(150 / (1 + d * d * d * d)), 255, 236, 190);
#ifdef PSP
                    strip.mColor[i] = color;
#else
                    strip.mColor[i].color = color;
#endif
                }
                r->RenderQuad(&strip, x + at * scale, top, 0, scale, scale);
            }
            // The gems light up one after the other: white, blue, black, red, green.
            static const int gems[5][3] = { { 255, 244, 200 }, { 70, 140, 255 }, { 170, 120, 215 }, { 255, 80, 50 }, { 60, 220, 110 } };
            for (int i = 0; i < 5; ++i)
            {
                const float turn = i * 1.2566371f;
                const float glow = cosf(mTime * 1.6f - turn);
                if (glow <= 0) continue;
                JQuad spot(sheet->mTex, 211, 1, 16, 16);
                spot.SetHotSpot(8, 8);
                spot.SetColor(SCREEN_COLOR((int)(170 * glow * glow), gems[i][0], gems[i][1], gems[i][2]));
                r->RenderQuad(&spot, x + (30.5f + 13.5f * sinf(turn)) * scale, top + (37.5f - 13.5f * cosf(turn)) * scale, 0, scale, scale);
            }
            r->SetTexBlend(BLEND_SRC_ALPHA, BLEND_ONE_MINUS_SRC_ALPHA);
        }
    }
    else
    {
        //the place for a new binder: only its outline
        float top = kShelfY - (compact ? 75 : 126) - lift;
        sprite(24, 0, 32, 140, x, top, SCREEN_COLOR(chosen ? 150 : 70, 150, 140, 120), 26 / 32.0f, compact ? 75.f / 140 : 0.9f);
        write("+", x + 13, top + (compact ? 26 : 52), 1.4f, gold(chosen ? 255 : 150), JGETEXT_CENTER);
    }
    font->SetColor(SCREEN_COLOR(255, 255, 255, 255));
}

//One of the player's own binders, its cover to the front, with the art of the card that was chosen for it, or of its first one
void GameStateBinders::renderMine(const ShelfItem& item, float x, float bottom, bool chosen)
{
    const Binder& binder = mData.binders[item.ref];
    const Look& look = lookOf(mData);
    const int * dye = look.dyes[binder.color % look.nbDyes];
    const BinderCover::Size size = mRowsPerCase == 2 ? BinderCover::SMALL : BinderCover::TALL;
    const float width = BinderCover::widthOf(size), height = BinderCover::heightOf(size), top = bottom - height;
    const int picture = binder.pictureId();
    if (mCover.render(binder.name, dye, picture ? MTGCollection()->getCardById(picture) : NULL, x, top, size, chosen, mCoverArt, true, false))
        return;
    sprite(126, 0, 88, 124, x, top, SCREEN_COLOR(255, dye[0], dye[1], dye[2]), width / 88, height / 124);
    write(binder.name, x + width / 2, top + height * 0.4f, size == BinderCover::SMALL ? 0.75f : 0.9f, gold(), JGETEXT_CENTER, width - 12);
}

void GameStateBinders::renderShelf()
{
    JRenderer * r = JRenderer::GetInstance();
    JQuadPtr background = WResourceManager::Instance()->RetrieveTempQuad(string("binder_shelf") + lookOf(mData).suffix + ".jpg", TEXTURE_SUB_5551);
    if (background.get())
        r->RenderQuad(background.get(), 0, 0, 0, SCREEN_WIDTH_F / background->mWidth, SCREEN_HEIGHT_F / background->mHeight);
    else
        r->FillRect(0, 0, SCREEN_WIDTH_F, SCREEN_HEIGHT_F, SCREEN_COLOR(255, 20, 14, 10));

    if (mShelf.empty()) return;
    const ShelfItem& item = mShelf[mChosen];
    const ShelfItem& from = mMotion.moving() ? mShelf[mShelfFrom] : item;
    const int bookcase = item.row / mRowsPerCase;
    const int previous = from.row / mRowsPerCase;
    const bool pan = previous != bookcase && background.get();
    const float top = ShelfMotion::top(), height = ShelfMotion::height();
    const float shift = pan ? mMotion.shift() : 0;
    // Move the wood and its contents as a unit. Only draw rows touching the window.
    for (int pass = pan ? 1 : 0; pass >= 0; --pass)
    {
        const int page = pass ? previous : bookcase;
        const float offset = pass ? mMotion.shiftOfOld() : shift;
        if (pan && background)
            ShelfMotion::wood(background.get(), offset);
        if (mRowsPerCase == 2 && background)
            ShelfMotion::plank(background.get(), offset);
        for (size_t i = 0; i < mShelf.size(); ++i)
        {
            const ShelfItem& spine = mShelf[i];
            if (spine.row / mRowsPerCase != page) continue;
            const float y = (mRowsPerCase == 2 && spine.row % 2 == 0 ? 103 : 196) + offset;
            if (y < top || y - (mRowsPerCase == 2 ? 82 : 146) >= top + height) continue;
            renderSpine(spine, kShelfLeft + spine.x, y, (int)i == mChosen);
        }
    }

    // Within a bookcase the gold bookmark itself travels between the two shelves.
    const float x = kShelfLeft + item.x + item.width / 2;
    const float y = (mRowsPerCase == 2 && item.row % 2 == 0 ? 105 : 198) + shift;
    float mx = x, my = y;
    if (previous == bookcase && mMotion.moving())
        mMotion.travel(mx, my, kShelfLeft + from.x + from.width / 2, y + (from.row - item.row) * 93);
    sprite(208, 144, 12, 8, mx - 6, my, SCREEN_COLOR(255, 255, 255, 255));
    if (pan && background)
        ShelfMotion::mask(background.get());
    renderTabs();

    //the plate under the shelf tells about the chosen binder
    char buffer[256];
    if (item.kind == KIND_SET)
    {
        write(setName(item.ref), 14, 215, 1.1f, gold(), JGETEXT_LEFT, 236);
        string year = item.date.substr(0, 4);
        if (item.have)
            sprintf(buffer, _("%s   %i of %i cards   %i%%").c_str(), year.c_str(), item.have, item.total, item.have * 100 / item.total);
        else
            sprintf(buffer, _("%s   %i cards, none yet").c_str(), year.c_str(), item.total);
        write(buffer, 14, 233, 0.85f, pale());
        if (item.fresh)
        {
            sprintf(buffer, _("%i new").c_str(), item.fresh);
            write(buffer, 250, 233, 0.85f, gold(), JGETEXT_RIGHT);
        }
        const char * names[NB_RARITIES] = { "Mythic", "Rare", "Uncommon", "Common" };
        float x = 262;
        for (int i = 0; i < NB_RARITIES; ++i)
        {
            if (!item.totalBy[i]) continue;
            write(_(names[i]), x, 216, 0.75f, pale(210));
            bar(x, 229, 46, 3, item.haveBy[i], item.totalBy[i]);
            sprintf(buffer, "%i / %i", item.haveBy[i], item.totalBy[i]);
            write(buffer, x, 235, 0.75f, pale());
            x += 54;
        }
    }
    else if (item.kind == KIND_MINE)
    {
        write(mData.binders[item.ref].name, 14, 215, 1.1f, gold());
        sprintf(buffer, item.total == 1 ? _("Your own binder   %i card").c_str() : _("Your own binder   %i cards").c_str(), item.total);
        write(buffer, 14, 233, 0.85f, pale());
    }
    else if (item.kind == KIND_FOILS)
    {
        write(_("Special cards"), 14, 215, 1.1f, gold());
        sprintf(buffer, _("%i unlocked").c_str(), item.total);
        write(buffer, 14, 233, 0.85f, pale());
    }
    else
    {
        write(_("A new binder"), 14, 215, 1.1f, gold());
        write(_("Give it a name, then put in it the cards you want to show"), 14, 233, 0.85f, pale());
    }

    if (mProgress) return; //the box has its own buttons
    mHintX = 12;
    hint(JGE_BTN_OK, item.kind == KIND_NEW ? _("Create") : _("Open"));
    hint(JGE_BTN_CANCEL, _("Sort"));
    hint(JGE_BTN_PRI, _("Menu"));
    hint(JGE_BTN_SEC, _("Back"));
    const char * sorts[NB_SORTS] = { "Newest sets first", "Fullest sets first", "Sets by name" };
    snprintf(buffer, sizeof(buffer), "%s   %i / %i", _(sorts[mSort]).c_str(), bookcase + 1, mShelf.back().row / mRowsPerCase + 1);
    write(buffer, SCREEN_WIDTH_F - 12, kHintY, 0.85f, pale(200), JGETEXT_RIGHT, 190);
}

void GameStateBinders::shelfMenu()
{
    showMenu(_("Binders").c_str());
    if (mData.binders.size() < BinderData::kMaxBinders) mMenu->Add(CHOICE_NEW, _("New binder"));
    if (!mShelf.empty() && mShelf[mChosen].kind == KIND_MINE)
    {
        mMenu->Add(CHOICE_PERSONALIZE, _("Personalize"));
        mMenu->Add(CHOICE_DELETE, _("Delete this binder"));
    }
    mMenu->Add(CHOICE_PROGRESS, _("Set progress"));
    mMenu->Add(CHOICE_SORT, _("Sort the sets differently"));
    mMenu->Add(CHOICE_LOOK, _("Another look for the binders"));
    mMenu->Add(kCancelMenuID, _("Cancel"));
}

// ---------------------------------------------------------------------------------------------- the open binder

int GameStateBinders::pageCount() const
{
    return std::max(1, ((int) mCards.size() + kPerPage - 1) / kPerPage);
}

MTGCard * GameStateBinders::chosenCard() const
{
    size_t index = (size_t) (mPage * kPerPage + mSel);
    return index < mCards.size() ? mCards[index] : NULL;
}

void GameStateBinders::openItem(const ShelfItem& item)
{
    mOpenKind = item.kind;
    mOpenRef = item.ref;
    mPickFor = -1;
    mAll.clear();
    MTGAllCards * all = MTGCollection();
    if (item.kind == KIND_SET)
    {
        for (map<int, MTGCard *>::iterator it = all->collection.begin(); it != all->collection.end(); ++it)
            if (inBinders(it->second) && it->second->setId == item.ref) mAll.push_back(it->second);
        std::sort(mAll.begin(), mAll.end(), WCSortCollector());
        mTitle = setName(item.ref);
    }
    else if (item.kind == KIND_FOILS)
    {
        const std::set<int>& foils = mPlayer->collection->foilPrintings;
        for (std::set<int>::const_iterator it = foils.begin(); it != foils.end(); ++it)
        {
            MTGCard * card = all->getCardById(*it);
            if (inBinders(card)) mAll.push_back(card);
        }
        std::sort(mAll.begin(), mAll.end(), WCSortCollector());
        mTitle = _("Special cards");
    }
    else
    {
        const Binder& binder = mData.binders[item.ref];
        for (size_t i = 0; i < binder.cards.size(); ++i)
        {
            MTGCard * card = all->getCardById(binder.cards[i]);
            if (card) mAll.push_back(card);
        }
        mTitle = binder.name;
    }
    mShow = SHOW_ALL;
    mPage = mSel = 0;
    mCloser = false;
    mOpen = true;
    mTurn = 0;
    mTurnDirection = 1;
    applyShow(NULL);
}

void GameStateBinders::openPicker(int binder)
{
    //every card of the player, to pick from
    mPickFor = binder;
    mAll.clear();
    MTGAllCards * all = MTGCollection();
    for (map<int, int>::iterator it = mPlayer->collection->cards.begin(); it != mPlayer->collection->cards.end(); ++it)
    {
        if (it->second <= 0) continue;
        MTGCard * card = all->getCardById(it->first);
        if (inBinders(card)) mAll.push_back(card);
    }
    std::sort(mAll.begin(), mAll.end(), WCSortCollector());
    mTitle = _("Cards for") + " " + mData.binders[binder].name;
    mShow = SHOW_ALL;
    mPage = mSel = 0;
    mTurn = 0;
    applyShow(NULL);
}

void GameStateBinders::closeBinder()
{
    MenuSound::play(MenuSound::CLOSE);
    leavePage();
    if (mDirty)
    {
        mData.save();
        mDirty = false;
    }
    if (mPickFor >= 0)
    {
        //back from picking to the binder itself
        ShelfItem item;
        item.kind = KIND_MINE;
        item.ref = mPickFor;
        openItem(item);
        return;
    }
    mOpen = false;
    buildShelf();
    selectOnShelf(mOpenKind, mOpenRef);
}

void GameStateBinders::applyShow(MTGCard * keep)
{
    mCards.clear();
    mHave = 0;
    bool filter = mOpenKind == KIND_SET && mPickFor < 0;
    for (size_t i = 0; i < mAll.size(); ++i)
    {
        bool mine = owned(mAll[i]) > 0;
        if (mine) ++mHave;
        if (filter && ((mShow == SHOW_MISSING && mine) || (mShow == SHOW_OWNED && !mine))) continue;
        mCards.push_back(mAll[i]);
    }
    vector<MTGCard *>::iterator it = keep ? std::find(mCards.begin(), mCards.end(), keep) : mCards.end();
    if (it != mCards.end())
    {
        int index = (int) (it - mCards.begin());
        mPage = index / kPerPage;
        mSel = index % kPerPage;
    }
    if (mPage >= pageCount()) mPage = pageCount() - 1;
    int onPage = std::min(kPerPage, (int) mCards.size() - mPage * kPerPage);
    if (mSel >= onPage) mSel = std::max(0, onPage - 1);
    forgetAsked();
    mRest = 0;
    mPageTime = 0;
}

void GameStateBinders::leavePage()
{
    //the cards of this page have been seen: they are not new any more
    if (mPickFor >= 0) return;
    for (int i = 0; i < kPerPage; ++i)
    {
        size_t index = (size_t) (mPage * kPerPage + i);
        if (index < mCards.size() && mData.clearNew(mCards[index]->getMTGId())) mDirty = true;
    }
}

void GameStateBinders::turnPage(int direction)
{
    if (mPage + direction < 0 || mPage + direction >= pageCount()) return;
    leavePage();
#ifdef PSP
    mFlyingTip = false;
#endif
    mPage += direction;
    mTurn = 0;
    mTurnDirection = direction;
    int onPage = std::min(kPerPage, (int) mCards.size() - mPage * kPerPage);
    if (mSel >= onPage) mSel = std::max(0, onPage - 1);
    forgetAsked();
    mRest = 0;
    mPageTime = 0;
    //no two pages in a row sound the same
    int pick = rand() % kNbPageSounds;
    if (pick == mLastPageSound) pick = (pick + 1) % kNbPageSounds;
    mLastPageSound = pick;
    char name[32];
    if (pick == 0)
        sprintf(name, "page_turn.wav");
    else
        sprintf(name, "page_turn_%d.wav", pick + 1);
    WResourceManager::Instance()->PlaySample(name);
}

void GameStateBinders::updatePages(float dt)
{
    mTurn = std::min(1.0f, mTurn + dt / kTurnTime);
    mRest += dt;
    mPageTime += dt;
    if (mCloser && !options[Options::NOFOILPREVIEW].number)
        mTilt.update(dt, mEngine->GetAnalogX(), mEngine->GetAnalogY());

    JButton key;
    while ((key = mEngine->ReadButton()))
    {
        //the pockets are six columns and three rows over the two pages
        int column = (mSel / 9) * 3 + mSel % 3, row = (mSel % 9) / 3;
        const int before = mPage * kPerPage + mSel, page = mPage;
        switch (key)
        {
        case JGE_BTN_LEFT:
            if (--column < 0)
            {
                if (mPage > 0)
                {
                    turnPage(-1);
                    column = 5;
                }
                else
                    column = 0;
            }
            break;
        case JGE_BTN_RIGHT:
            if (++column > 5)
            {
                if (mPage + 1 < pageCount())
                {
                    turnPage(1);
                    column = 0;
                }
                else
                    column = 5;
            }
            break;
        case JGE_BTN_UP:
            if (row > 0) --row;
            break;
        case JGE_BTN_DOWN:
            if (row < 2) ++row;
            break;
        case JGE_BTN_PREV:
            turnPage(-1);
            continue;
        case JGE_BTN_NEXT:
            turnPage(1);
            continue;
        case JGE_BTN_OK:
            if (mPickFor >= 0)
            {
                MTGCard * card = chosenCard();
                if (card)
                {
                    mData.binders[mPickFor].toggle(card->getMTGId());
                    MenuSound::play(MenuSound::ADD);
                    mDirty = true;
                }
            }
            else if (chosenCard())
            {
                mCloser = !mCloser;
                MenuSound::play(MenuSound::CARD);
                mTilt = InspectTilt();
                mFoilPreview = binderInk(chosenCard()) == TEXTURE_SUB_FOIL;
            }
            continue;
        case JGE_BTN_CANCEL:
            if (mCloser)
            {
                //only a card the player has in that finish. In the binder of special cards it is always there
                if (!options[Options::NOFOILPREVIEW].number && mOpenKind != KIND_FOILS && binderInk(chosenCard()) == TEXTURE_SUB_FOIL)
                    mFoilPreview = !mFoilPreview;
            }
            else if (mOpenKind == KIND_SET && mPickFor < 0)
            {
                mShow = (mShow + 1) % NB_SHOWS;
                applyShow(chosenCard());
                MenuSound::play(MenuSound::TAB);
            }
            continue;
        case JGE_BTN_PRI:
            if (mPickFor < 0 && mOpenKind != KIND_FOILS)
            {
                mCloser = false;
                pagesMenu();
                return;
            }
            continue;
        case JGE_BTN_SEC:
        case JGE_BTN_MENU:
            if (mCloser)
            {
                mCloser = false;
                MenuSound::play(MenuSound::CARD);
            }
            else
            {
                closeBinder();
                return;
            }
            continue;
        default:
            continue;
        }
        int onPage = std::min(kPerPage, (int) mCards.size() - mPage * kPerPage);
        mSel = std::max(0, std::min((column / 3) * 9 + row * 3 + column % 3, onPage - 1));
        if (mPage * kPerPage + mSel != before)
        {
            if (mPage == page) //the page that turns has its own sound
                MenuSound::play(MenuSound::MOVE);
            mRest = 0;
#ifdef PSP
            mFlyingTip = false;
#endif
        }
    }
#ifdef PSP
    if (!mCloser) mFlyingTip = false;
    else if (!mFlyingTip && chosenCard() && chosenCard()->data->basicAbilities[Constants::FLYING])
        mFlyingTip = Learning::first(Learning::FLYING);
#endif
}

// Preload the same edition that the pocket and selected-card views use.
int GameStateBinders::binderInk(MTGCard * card) const
{
    if (options[Options::NOFOILEFFECTS].number || !unlockedFoil(card)) return CACHE_NORMAL;
    return (mOpenKind==KIND_FOILS || owned(card)>0) ? TEXTURE_SUB_FOIL : CACHE_NORMAL;
}

void GameStateBinders::renderBigCard(MTGCard * card, bool closer)
{
    JRenderer * r = JRenderer::GetInstance();
    //the whole picture once the choice has settled; until then what is already in memory
    //(on the PSP a picture that is not loaded yet comes as the back of a card: never show that)
    const bool preview = closer && !options[Options::NOFOILPREVIEW].number;
    const bool special = binderInk(card) == TEXTURE_SUB_FOIL;
    const bool rich = special && (!preview || mFoilPreview);
    const int style = (closer || mRest > kRestTime) ? RETRIEVE_NORMAL : RETRIEVE_EXISTING;
    JQuadPtr quad = WResourceManager::Instance()->RetrieveCard(card, style, rich ? TEXTURE_SUB_FOIL : CACHE_NORMAL);
    if (rich && isPlaceholder(quad.get()))
        quad = WResourceManager::Instance()->RetrieveCard(card, RETRIEVE_EXISTING);
    if (isPlaceholder(quad.get())) quad = WResourceManager::Instance()->RetrieveCard(card, RETRIEVE_EXISTING, TEXTURE_SUB_THUMB | binderInk(card));
    if (isPlaceholder(quad.get())) quad = JQuadPtr();
    float x = closer ? SCREEN_WIDTH_F / 2 : kBigX, y = closer ? SCREEN_HEIGHT_F / 2 : kBigY, height = closer ? 262.0f : kBigHeight;
    if (!quad.get() || quad->mHeight < quad->mWidth)
    {
        if (closer)
            CardGui::DrawCard(card, Pos(x,y,.90f,0,255),DrawMode::kText);
        else
            write(card->data->getName(), kBigX, kBigY - 6, 1, pale(), JGETEXT_CENTER, 140);
        return;
    }
    float scale = height / quad->mHeight, width = quad->mWidth * scale;
    if (!closer) sprite(172, 144, 32, 32, x - width / 2 - 20, y - height / 2 - 16, SCREEN_COLOR(200, 255, 255, 255), (width + 52) / 32, (height + 52) / 32);
    bool mine = owned(card) > 0 || mOpenKind == KIND_FOILS;
    quad->SetHotSpot(quad->mWidth / 2, quad->mHeight / 2);
    //a missing card stays in the dark on the table, but can be read when looked at closer
    quad->SetColor(mine || closer ? SCREEN_COLOR(255, 255, 255, 255) : SCREEN_COLOR(255, 96, 98, 108));
    if (preview)
        FoilFinish::inspect(quad.get(), x, y, width, height, mTilt, rich, !options[Options::NOCARDGLARE].number);
    else
    {
        r->RenderQuad(quad.get(), x, y, 0, scale, scale);
        if (rich)
            CardGui::DrawFoil(quad.get(), x, y, 0, scale, scale);
    }
    quad->SetColor(SCREEN_COLOR(255, 255, 255, 255));
    if (preview)
    {
        if (special && mOpenKind != KIND_FOILS) write(_("Foil unlocked"), 72, 108, 1, gold(), JGETEXT_CENTER, 126);
        write(_("Stick to tilt"), 72, 130, .85f, pale(), JGETEXT_CENTER, 126);
        const bool both = special && mOpenKind != KIND_FOILS;
        if (both) SimpleMenu::RenderButtonHint(JGE_BTN_CANCEL, mFoilPreview ? _("Plain") : translateAs("Foil", "finish"), 28, 160);
        SimpleMenu::RenderButtonHint(JGE_BTN_SEC, _("Back"), 28, both ? 182 : 160);
    }
}

/**
 * While the player looks at a page, loads what they are likely to want next: the whole picture of the cards around
 * the chosen one, then the small pictures of the next page. One at a time, so that the loader is free at once
 * for what the player does ask for.
 */
void GameStateBinders::warmUp()
{
    WResourceManager * resources = WResourceManager::Instance();
    const int onPage = std::min(kPerPage, (int) mCards.size() - mPage * kPerPage), first = mPage * kPerPage;
    if (mSel < onPage && mRest > kRestTime && !isPlaceholder(resources->RetrieveCard(mCards[first + mSel], RETRIEVE_EXISTING, binderInk(mCards[first + mSel])).get()))
    {
        if (mNearFor != first + mSel)
        {
            mNearFor = first + mSel;
            for (int i = 0; i < 4; ++i)
                mNearAsked[i] = false;
        }
        //the pockets are six columns and three rows over the two pages
        const int column = (mSel / 9) * 3 + mSel % 3, row = (mSel % 9) / 3;
        const int steps[4][2] = { { 1, 0 }, { -1, 0 }, { 0, 1 }, { 0, -1 } };
        for (int i = 0; i < 4; ++i)
        {
            int c = column + steps[i][0], r = row + steps[i][1];
            if (c < 0 || c > 5 || r < 0 || r > 2) continue;
            int pocket = (c / 3) * 9 + r * 3 + c % 3;
            if (pocket >= onPage || !isPlaceholder(resources->RetrieveCard(mCards[first + pocket], RETRIEVE_EXISTING, binderInk(mCards[first + pocket])).get())) continue;
            if (mNearAsked[i])
            {
                if (mTime - mNearAt < kGiveUp) return; //on its way
                continue;
            }
            resources->RetrieveCard(mCards[first + pocket], RETRIEVE_NORMAL, binderInk(mCards[first + pocket]));
            mNearAsked[i] = true;
            mNearAt = mTime;
            return;
        }
    }

    if (mWarm >= kPerPage) return;
    int next = (mPage + 1) * kPerPage + mWarm;
    if (next >= (int) mCards.size())
        mWarm = kPerPage;
    else if (!isPlaceholder(resources->RetrieveCard(mCards[next], RETRIEVE_EXISTING, TEXTURE_SUB_THUMB | binderInk(mCards[next])).get()))
        ++mWarm;
    else if (mWarmAsked != next)
    {
        resources->RetrieveCard(mCards[next], RETRIEVE_THUMB, binderInk(mCards[next]));
        mWarmAsked = next;
        mWarmAt = mTime;
    }
    else if (mTime - mWarmAt > kGiveUp)
        ++mWarm;
}

void GameStateBinders::renderPages()
{
    JRenderer * r = JRenderer::GetInstance();
    JQuadPtr background = WResourceManager::Instance()->RetrieveTempQuad(string("binder_table") + lookOf(mData).suffix + ".jpg", TEXTURE_SUB_5551);
    if (background.get())
        r->RenderQuad(background.get(), 0, 0, 0, SCREEN_WIDTH_F / background->mWidth, SCREEN_HEIGHT_F / background->mHeight);
    else
        r->FillRect(0, 0, SCREEN_WIDTH_F, SCREEN_HEIGHT_F, SCREEN_COLOR(255, 20, 14, 10));

    const bool ofSet = mOpenKind == KIND_SET && mPickFor < 0;
    char buffer[256];
    write(mTitle, 10, 5, 1.1f, gold(), JGETEXT_LEFT, 170);
    if (ofSet)
    {
        const int have = mHave;
        const char * shows[NB_SHOWS] = { "%i of %i", "%i of %i   only the missing", "%i of %i   only mine" };
        sprintf(buffer, _(shows[mShow]).c_str(), have, (int) mAll.size());
        write(buffer, 316, 7, 0.85f, pale(), JGETEXT_RIGHT);
        bar(10, 21, 306, 2, have, (int) mAll.size());
    }
    else
    {
        const int total = (int) (mPickFor >= 0 ? mData.binders[mPickFor].cards.size() : mAll.size());
        const char * count = mPickFor >= 0 ? "%i in the binder" : total == 1 ? "%i card" : "%i cards";
        sprintf(buffer, _(count).c_str(), total);
        write(buffer, 316, 7, 0.85f, pale(), JGETEXT_RIGHT);
    }

    int onPage = std::min(kPerPage, (int) mCards.size() - mPage * kPerPage);
    int budget = kThumbsPerFrame;
    float turn = easeOut(mTurn), slide = (1 - turn) * 12 * mTurnDirection;
    int alpha = (int) (255 * turn);
    bool allTried = true;
    int waiting = 0, asked = 0;
    int ownedBySide[2] = { 0, 0 }, cardsBySide[2] = { 0, 0 };
    for (int i = 0; i < onPage; ++i)
    {
        MTGCard * card = mCards[mPage * kPerPage + i];
        int side = i / 9, pocket = i % 9;
        float x = kPageX[side] + kPocketX + (pocket % 3) * kPocketStepX + slide, y = kPageY + kPocketY + (pocket / 3) * kPocketStepY;
        int count = owned(card);
        ++cardsBySide[side];
        if (count) ++ownedBySide[side];

        const int ink=binderInk(card);
        JQuadPtr quad = WResourceManager::Instance()->RetrieveCard(card, RETRIEVE_EXISTING, TEXTURE_SUB_THUMB | ink);
        if (isPlaceholder(quad.get()))
        {
            //asked for once, and twice more if it does not come: the loader may have dropped the request
            bool late = mTime - mAskedAt[i] > kGiveUp;
            if (mAsks[i] == 0 || (late && mAsks[i] < 3))
            {
                if (budget > 0 && mWaiting + asked < kMaxWaiting)
                {
                    quad = WResourceManager::Instance()->RetrieveCard(card, RETRIEVE_THUMB, ink);
                    ++mAsks[i];
                    mAskedAt[i] = mTime;
                    --budget;
                    ++asked;
                    late = false;
                }
                else if (mAsks[i] == 0)
                    allTried = false;
            }
            if (mAsks[i] && !late && isPlaceholder(quad.get())) ++waiting;
        }
        if (isPlaceholder(quad.get())) quad = JQuadPtr(); //still loading: an empty pocket rather than the back of a card
        if (quad.get())
        {
            quad->SetHotSpot(quad->mWidth / 2, quad->mHeight / 2);
            //the cards that are missing wait in the dark
            quad->SetColor((count || mOpenKind==KIND_FOILS) ? SCREEN_COLOR(alpha, 255, 255, 255) : SCREEN_COLOR(alpha, 62, 64, 74));
            r->RenderQuad(quad.get(), x + kCardWidth / 2, y + kCardHeight / 2, 0, kCardWidth / quad->mWidth, kCardHeight / quad->mHeight);
            if (ink==TEXTURE_SUB_FOIL)
                CardGui::DrawFoil(quad.get(),x+kCardWidth/2,y+kCardHeight/2,0,kCardWidth/quad->mWidth,kCardHeight/quad->mHeight,alpha);
            quad->SetColor(SCREEN_COLOR(255, 255, 255, 255));
        }
        else if (mPageTime > kNameDelay)
            write(card->data->getName(), x + kCardWidth / 2, y + 26, 0.7f, count ? pale(alpha) : pale(alpha / 3), JGETEXT_CENTER, kCardWidth - 4);
        sprite(56, 144, 45, 64, x, y, SCREEN_COLOR(alpha, 255, 255, 255));

        if (count > 1)
        {
            sprintf(buffer, "x%i", count);
            r->FillRect(x + 29, y + 53, 16, 11, SCREEN_COLOR(alpha * 220 / 255, 20, 14, 6));
            write(buffer, x + 37, y + 54, 0.75f, gold(alpha), JGETEXT_CENTER);
        }
        if (mPickFor >= 0 && mData.binders[mPickFor].has(card->getMTGId()))
            sprite(152, 144, 16, 16, x + 30, y - 2, SCREEN_COLOR(alpha, 255, 255, 255));
        else if (mPickFor < 0 && count && mData.isNew(card->getMTGId()))
        {
            r->FillRect(x + 8, y - 3, 29, 11, SCREEN_COLOR(alpha * 230 / 255, 26, 19, 8));
            r->DrawRect(x + 8, y - 3, 29, 11, SCREEN_COLOR(alpha, 205, 160, 70));
            write(_("New"), x + 22.5f, y - 2, 0.75f, gold(alpha), JGETEXT_CENTER);
        }
    }

    //a gold corner on a page of a set that has all its cards
    if (ofSet && mShow == SHOW_ALL)
        for (int side = 0; side < 2; ++side)
            if (cardsBySide[side] && ownedBySide[side] == cardsBySide[side])
                sprite(104, 144, 24, 24, kPageX[side] + kPageWidth - 24, kPageY, SCREEN_COLOR(alpha, 255, 255, 255));

    mWaiting = waiting;
    if (allTried && waiting == 0 && mTurn >= 1) warmUp();

    sprintf(buffer, _("Page %i of %i").c_str(), mPage + 1, pageCount());
    write(buffer, 160, 246, 0.75f, pale(190), JGETEXT_CENTER);

    MTGCard * card = chosenCard();
    if (!card)
    {
        const char * why = mPickFor >= 0 ? "You have no cards yet" : (mOpenKind == KIND_MINE ? "This binder is empty" : "No cards to show");
        if (mOpenKind == KIND_FOILS) why = "Open boosters to find foils";
        write(_(why), 82, 120, 1, pale(), JGETEXT_CENTER);
        if (mOpenKind == KIND_MINE && mPickFor < 0) write(ButtonHints::text("{pri}   Add cards"), 82, 138, 0.85f, gold(), JGETEXT_CENTER);
    }
    else
    {
        int side = mSel / 9, pocket = mSel % 9;
        float x = kPageX[side] + kPocketX + (pocket % 3) * kPocketStepX + slide, y = kPageY + kPocketY + (pocket / 3) * kPocketStepY;
        sprite(0, 144, 53, 72, x - 4, y - 4, SCREEN_COLOR(205 + (int) (50 * sinf(mTime * 5)), 255, 255, 255));

        renderBigCard(card, false);
        int count = owned(card);
        const char * rarities[NB_RARITIES] = { "Mythic", "Rare", "Uncommon", "Common" };
        string line;
        if (mPickFor >= 0)
            line = mData.binders[mPickFor].has(card->getMTGId()) ? _("In the binder") : _("Not in the binder");
        else if (count)
        {
            sprintf(buffer, _("You have %i").c_str(), count);
            line = buffer;
        }
        else
            line = mOpenKind == KIND_FOILS ? _("No copies owned") : _("Missing");
        write(line, kBigX, 235, 0.95f, count || mPickFor >= 0 ? gold() : pale(), JGETEXT_CENTER);
        line = unlockedFoil(card) && mOpenKind != KIND_FOILS ? _("Foil unlocked") : _(rarities[rarityOf(card)]);
        if (!ofSet) line = setName(card->setId) + "   " + line;
        write(line, kBigX, 247, 0.75f, pale(200), JGETEXT_CENTER, 150);
    }

    mHintX = 10;
    if (mPickFor >= 0)
    {
        hint(JGE_BTN_OK, _("Put in / take out"));
        hint(JGE_BTN_SEC, _("Done"));
    }
    else
    {
        hint(JGE_BTN_OK, _("Closer"));
        if (ofSet) hint(JGE_BTN_CANCEL, _("Missing / mine"));
        if (mOpenKind != KIND_FOILS) hint(JGE_BTN_PRI, _("Menu"));
        hint(JGE_BTN_SEC, _("Back"));
    }

    if (mCloser && card)
    {
        r->FillRect(0, 0, SCREEN_WIDTH_F, SCREEN_HEIGHT_F, SCREEN_COLOR(215, 6, 5, 8));
        renderBigCard(card, true);
#ifdef PSP
        if (mFlyingTip) Learning::flying(341,94,134);
#endif
    }
}

void GameStateBinders::pagesMenu()
{
    MTGCard * card = chosenCard();
    showMenu(mTitle.c_str());
    if (mOpenKind == KIND_SET)
    {
        if (card && owned(card))
            for (size_t i = 0; i < mData.binders.size(); ++i)
                mMenu->Add(CHOICE_BINDER + (int) i, (mData.binders[i].has(card->getMTGId()) ? _("Take out of") : _("Put in")) + " " + mData.binders[i].name);
        mMenu->Add(CHOICE_SHOW_ALL, _("Show all the cards"));
        mMenu->Add(CHOICE_SHOW_MISSING, _("Show only the missing"));
        mMenu->Add(CHOICE_SHOW_OWNED, _("Show only mine"));
    }
    else if (mOpenKind == KIND_MINE)
    {
        mMenu->Add(CHOICE_ADD, _("Add or remove cards"));
        if (card)
        {
            mMenu->Add(CHOICE_EARLIER, _("Move this card earlier"));
            mMenu->Add(CHOICE_LATER, _("Move this card later"));
            mMenu->Add(CHOICE_TAKE_OUT, _("Take this card out"));
        }
        mMenu->Add(CHOICE_PERSONALIZE, _("Personalize"));
        mMenu->Add(CHOICE_DELETE, _("Delete this binder"));
    }
    mMenu->Add(kCancelMenuID, _("Cancel"));
}

// ---------------------------------------------------------------------------------------------- menus, names, messages

void GameStateBinders::showMenu(const char * title)
{
    SAFE_DELETE(mMenu);
    mChoice = CHOICE_NONE;
    mMenu = NEW BinderMenu(this, title);
}

void GameStateBinders::ButtonPressed(int, int controlId)
{
    //only remember the choice: it is carried out once the menu is gone
    mChoice = controlId < CHOICE_SHOW_ALL ? CHOICE_NONE : controlId;
    if (mMenu) mMenu->Close();
}

void GameStateBinders::choose(int choice)
{
    if (choice >= CHOICE_LOOK_FIRST && choice < CHOICE_LOOK_FIRST + kNbLooks)
    {
        if (mData.look != choice - CHOICE_LOOK_FIRST)
        {
            mData.look = choice - CHOICE_LOOK_FIRST;
            mDirty = true;
            say(_(lookOf(mData).name));
        }
        return;
    }
    //the binder of the player that the choice is about
    int mine = -1;
    if (mOpen && mOpenKind == KIND_MINE)
        mine = mOpenRef;
    else if (!mOpen && !mShelf.empty() && mShelf[mChosen].kind == KIND_MINE)
        mine = mShelf[mChosen].ref;
    MTGCard * card = mOpen ? chosenCard() : NULL;

    switch (choice)
    {
    case CHOICE_SHOW_ALL:
    case CHOICE_SHOW_MISSING:
    case CHOICE_SHOW_OWNED:
        mShow = choice - CHOICE_SHOW_ALL;
        applyShow(card);
        break;
    case CHOICE_PROGRESS:
        openProgress();
        break;
    case CHOICE_LOOK:
        //all the looks, the one in use first
        showMenu(_("Look of the binders").c_str());
        mMenu->Add(CHOICE_LOOK_FIRST + (int) (&lookOf(mData) - kLooks), _(lookOf(mData).name) + " " + _("(now)"));
        for (int i = 0; i < kNbLooks; ++i)
            if (&kLooks[i] != &lookOf(mData)) mMenu->Add(CHOICE_LOOK_FIRST + i, _(kLooks[i].name));
        break;
    case CHOICE_SORT:
    {
        int kind = mShelf.empty() ? KIND_NEW : mShelf[mChosen].kind, ref = mShelf.empty() ? 0 : mShelf[mChosen].ref;
        mSort = (mSort + 1) % NB_SORTS;
        buildShelf();
        //to the first set of the new order, unless one of the player's own binders was chosen
        if (kind == KIND_SET)
        {
            for (size_t i = 0; i < mShelf.size(); ++i)
                if (mShelf[i].kind == KIND_SET)
                {
                    mChosen = (int) i;
                    break;
                }
        }
        else
            selectOnShelf(kind, ref);
        break;
    }
    case CHOICE_NEW:
        startTyping();
        break;
    case CHOICE_PERSONALIZE:
        if (mine >= 0)
        {
            mDressed = mine;
            mPersonalize = NEW PersonalizeBinder(mData.binders[mine], mine, lookOf(mData), mCover);
            mEngine->ResetInput();
        }
        break;
    case CHOICE_DELETE:
        if (mine >= 0)
        {
            showMenu((_("Delete") + " " + mData.binders[mine].name + "?").c_str());
            mMenu->Add(kCancelMenuID, _("No, keep it"));
            mMenu->Add(CHOICE_DELETE_YES, _("Yes, delete it"));
        }
        break;
    case CHOICE_DELETE_YES:
        if (mine >= 0)
        {
            mData.binders.erase(mData.binders.begin() + mine);
            mData.save();
            mDirty = false;
            mOpen = false;
            mChosen = 0;
            buildShelf();
        }
        break;
    case CHOICE_ADD:
        if (mine >= 0) openPicker(mine);
        break;
    case CHOICE_EARLIER:
    case CHOICE_LATER:
    case CHOICE_TAKE_OUT:
        if (mine >= 0 && card)
        {
            vector<int>& cards = mData.binders[mine].cards;
            vector<int>::iterator it = std::find(cards.begin(), cards.end(), card->getMTGId());
            if (it == cards.end()) break;
            if (choice == CHOICE_TAKE_OUT)
                cards.erase(it);
            else if (choice == CHOICE_EARLIER && it != cards.begin())
                std::iter_swap(it, it - 1);
            else if (choice == CHOICE_LATER && it + 1 != cards.end())
                std::iter_swap(it, it + 1);
            mDirty = true;
            ShelfItem item;
            item.kind = KIND_MINE;
            item.ref = mine;
            openItem(item);
            mTurn = 1;
            applyShow(card);
        }
        break;
    default:
        if (choice >= CHOICE_BINDER && choice < CHOICE_BINDER + (int) mData.binders.size() && card && owned(card))
        {
            Binder& binder = mData.binders[choice - CHOICE_BINDER];
            binder.toggle(card->getMTGId());
            mDirty = true;
            say((binder.has(card->getMTGId()) ? _("Put in") : _("Taken out of")) + " " + binder.name);
        }
        break;
    }
}

//The name of a new binder
void GameStateBinders::startTyping()
{
    if (mData.binders.size() >= BinderData::kMaxBinders) return;
    mTyped = "";
    options.keypadStart("", &mTyped);
    options.keypadTitle(_("Name of the binder"));
}

void GameStateBinders::closePersonalize()
{
    mPersonalize->save();
    SAFE_DELETE(mPersonalize);
    if (mDressed >= (int) mData.binders.size()) return;
    mData.save(); //both the binder and what was changed before
    mDirty = false;
    if (mOpen)
    {
        if (mOpenKind == KIND_MINE && mPickFor < 0) mTitle = mData.binders[mDressed].name;
    }
    else
    {
        buildShelf();
        selectOnShelf(KIND_MINE, mDressed);
    }
    mEngine->ResetInput();
}

void GameStateBinders::typed(const string& text)
{
    const string name = BinderData::properName(text);
    if (name.empty()) return;

    Binder fresh;
    fresh.name = name;
    fresh.color = (int) mData.binders.size() % lookOf(mData).nbDyes;
    mData.binders.push_back(fresh);
    const int binder = (int) mData.binders.size() - 1;
    mData.save();
    mDirty = false;
    if (!mOpen)
    {
        buildShelf();
        selectOnShelf(KIND_MINE, binder);
        if (mData.binders[binder].cards.empty())
        {
            //a new binder: straight to choosing what goes in it
            openItem(mShelf[mChosen]);
            openPicker(binder);
        }
    }
}

void GameStateBinders::say(const string& message)
{
    mBanner = message;
    mBannerTime = 3.5f;
}

void GameStateBinders::renderBanner()
{
    if (mBannerTime <= 0) return;
    int alpha = (int) (255 * clamp01(mBannerTime / 0.4f) * clamp01((3.5f - mBannerTime) / 0.15f));
    JRenderer * r = JRenderer::GetInstance();
    r->FillRect(0, 116, SCREEN_WIDTH_F, 34, SCREEN_COLOR(alpha * 220 / 255, 16, 11, 5));
    r->FillRect(0, 116, SCREEN_WIDTH_F, 1, gold(alpha * 3 / 4));
    r->FillRect(0, 149, SCREEN_WIDTH_F, 1, gold(alpha * 3 / 4));
    write(mBanner, SCREEN_WIDTH_F / 2, 126, 1.1f, gold(alpha), JGETEXT_CENTER, SCREEN_WIDTH_F - 30);
}

void GameStateBinders::hint(JButton icon, const string& text)
{
    mHintX = SimpleMenu::RenderButtonHint(icon, text, mHintX, kHintY) + 12;
}

void GameStateBinders::sprite(float fromX, float fromY, float width, float height, float x, float y, PIXEL_TYPE color, float scaleX, float scaleY)
{
    if (!mUi) return;
    JQuad quad(mUi, fromX, fromY, width, height);
    quad.SetColor(color);
    JRenderer::GetInstance()->RenderQuad(&quad, x, y, 0, scaleX, scaleY);
}

void GameStateBinders::Update(float dt)
{
    mTime += dt;
    if (mBannerTime > 0) mBannerTime -= std::min(dt, 0.05f);
    mCoverArt.update(dt);

    if (mPersonalize)
    {
        mPersonalize->update(dt);
        if (mPersonalize->isClosed()) closePersonalize();
        return;
    }
    mTip.say(Learning::leads() && !Learning::has(Learning::SAW_COLLECTION) && !mOpen && !mMenu && gTab != TAB_TROPHIES ? "All your cards live here. Each binder holds one set, and shows which cards you still miss." : NULL, true);
    mTip.update(dt);
    if (mTip.waits())
    {
        while (const JButton key = mEngine->ReadButton())
            if (mTip.reads(key))
                Learning::done(Learning::SAW_COLLECTION);
        return;
    }

    if (options.keypadActive())
    {
        options.keypadUpdate(dt);
        if (mTyped != "")
        {
            string name = options.keypadFinish();
            mTyped = "";
            typed(name);
        }
        return;
    }
    if (mMenu)
    {
        mMenu->Update(dt);
        if (mMenu->isClosed())
        {
            SAFE_DELETE(mMenu);
            int choice = mChoice;
            mChoice = CHOICE_NONE;
            if (choice != CHOICE_NONE) choose(choice);
        }
        return;
    }
    if (mOpen)
        updatePages(dt);
    else if (gTab == TAB_TROPHIES)
        updateTrophies(dt);
    else if (mProgress)
        updateProgress();
    else
        updateShelf(dt);
}

void GameStateBinders::Render()
{
    if (mPersonalize)
    {
        mPersonalize->render();
        return;
    }
    if (gTab == TAB_TROPHIES && !mOpen)
    {
        renderTrophies();
        renderBanner();
        return;
    }

    JQuadPtr sheet = WResourceManager::Instance()->RetrieveTempQuad(string("binder_ui") + lookOf(mData).suffix + ".png");
    mUi = sheet.get() ? sheet->mTex : NULL;
    JQuadPtr symbols = mOpen ? JQuadPtr() : WResourceManager::Instance()->RetrieveTempQuad("binder_symbols.png");
    mSymbols = symbols.get() ? symbols->mTex : NULL;
    JQuadPtr back = WResourceManager::Instance()->GetQuad(kGenericCardID), backThumb = WResourceManager::Instance()->GetQuad(kGenericCardThumbnailID);
    mBack = back.get() ? back->mTex : NULL;
    mBackThumb = backThumb.get() ? backThumb->mTex : NULL;

    if (mOpen)
        renderPages();
    else
        renderShelf();
    if (mProgress && !mOpen)
        renderSetProgress();
    renderBanner();
    mTip.render(120, 100, 240);
    if (mMenu) mMenu->Render();
    if (options.keypadActive()) options.keypadRender();
    mUi = NULL;
    mSymbols = NULL;
}
