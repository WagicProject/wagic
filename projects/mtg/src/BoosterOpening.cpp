#include "PrecompiledHeader.h"

#include "BoosterOpening.h"
#include "PackSurface.h"
#include "GameStateBinders.h"
#include "CardGui.h"
#include "GameApp.h"
#include "MTGCard.h"
#include "MTGDeck.h"
#include "SimpleMenu.h"
#include "Translate.h"
#include "WFont.h"
#include "WResourceManager.h"

using std::string;
using std::vector;

namespace
{
    const float kCenterX = SCREEN_WIDTH_F / 2 + 12;
    const float kCenterY = 126;
    const float kCardZoom = 0.9f; //a card image is 250 pixels high at zoom 1

    //Size of the packs that have no picture of their own
    const float kPackWidth = 124;
    const float kPackHeight = 206;
    const float kCrimpHeight = 14; //the strip that is torn off
    const float kPicturePackHeight = 214;
    const float kPictureMaxWidth = 250; //some packs are wider than tall
    const float kRibWidth = 4; //the strip peels off in pieces of this size

    const float kGripTime = .14f;
    const float kTearTime = 0.45f; //how long the button must be held to tear the pack
    const float kTearPerPress = 0.22f; //tapping the button works too
    const float kPackEnterTime = 0.35f;
    const float kBurstTime = 0.8f;
    const float kColumn = 2; //the top of the pack is drawn in columns this wide, each one cut where the tear passes
    const float kFlyTime = 0.25f; //from the middle of the screen to the revealed cards
    const float kAutoAdvanceDelay = 0.35f; //when the button is held down

    const float kBinderFlyTime = 0.5f; //from the middle of the screen into its pocket
    const float kOpenTime = 0.2f;
    const float kSettleTime = 1.75f; //the last card gets into the binder, which closes
    const float kBinderX = 385, kBinderY = 60, kBinderWidth = 74, kBinderHeight = 104;
    const float kPocketStepX = 22.6f, kPocketStepY = 32.4f, kPocketCard = 29.5f; //nine pockets
    const float kSideX = SCREEN_WIDTH_F - 57;

    const size_t kMaxSparks = 64;
    const int kRays = 8;

    const char * const kBlankPicture = "booster_blank.png";
    const char * const kTearSound = "pack_tear.wav";
    const int kNbFlipSounds = 3; //card_flip.wav, card_flip_2.wav, card_flip_3.wav

    //No two cards in a row sound the same
    void playFlip()
    {
        static int last = -1;
        int pick = rand() % kNbFlipSounds;
        if (pick == last) pick = (pick + 1) % kNbFlipSounds;
        last = pick;
        char name[32];
        if (pick == 0)
            sprintf(name, "card_flip.wav");
        else
            sprintf(name, "card_flip_%d.wav", pick + 1);
        WResourceManager::Instance()->PlaySample(name);
    }
    const char * const kRareSound = "card_rare.wav";

    //A foil: light gathers around its back, the fanfare climbs, and it turns over on the top note
    const float kPartyDelay = 0.95f, kPartyFlip = 0.45f, kPartySong = 0.4f, kPartyTime = 2.2f;

    float clamp01(float value)
    {
        return value < 0 ? 0 : (value > 1 ? 1 : value);
    }

    float easeOut(float t)
    {
        t = 1 - clamp01(t);
        return 1 - t * t * t;
    }

    float randomUnit()
    {
        return rand() / (float) RAND_MAX;
    }

    PIXEL_TYPE fade(int r, int g, int b, float alpha)
    {
        return SCREEN_COLOR((int) (255 * clamp01(alpha)), r, g, b);
    }

    bool isSpecial(const MTGCard * card)
    {
        char rarity = card->getRarity();
        return rarity == Constants::RARITY_R || rarity == Constants::RARITY_M || rarity == Constants::RARITY_S;
    }

    //The color that hints at, then celebrates, the rarity of a card
    PIXEL_TYPE rarityColor(const MTGCard * card, float alpha)
    {
        switch (card->getRarity())
        {
        case Constants::RARITY_M:
            return fade(255, 120, 30, alpha);
        case Constants::RARITY_R:
            return fade(255, 210, 80, alpha);
        case Constants::RARITY_S:
            return fade(190, 120, 255, alpha);
        case Constants::RARITY_U:
            return fade(150, 200, 235, alpha);
        default:
            return fade(225, 225, 225, alpha);
        }
    }

    string rarityName(const MTGCard * card)
    {
        switch (card->getRarity())
        {
        case Constants::RARITY_M:
            return _("Mythic");
        case Constants::RARITY_R:
            return _("Rare");
        case Constants::RARITY_S:
            return _("Special");
        case Constants::RARITY_U:
            return _("Uncommon");
        case Constants::RARITY_L:
            return _("Land");
        default:
            return _("Common");
        }
    }

    const float kBackBorder = 0.045f; //of the width of a card
    const int kMaxPile = 16;
    const float kPileX = 0.35f, kPileY = 0.6f; //how much of each card shows below the one that lies on it

    //A card with round corners, in one color
    void cardShape(float x, float y, float width, float height, float turn, PIXEL_TYPE color)
    {
        static const float at[4][2] = { { 0, 1 }, { 0.293f, 0.293f }, { 1, 0 }, { 0, 0 } }; //the corner of the unit square, cut in two
        const float radius = std::min(height * 0.032f, width / 2), c = cosf(turn), s = sinf(turn);
        float xs[12], ys[12];
        for (int k = 0; k < 4; ++k)
            for (int j = 0; j < 3; ++j)
            {
                //clockwise from the top left
                const float * p = at[k % 2 ? 2 - j : j];
                const float dx = (k == 0 || k == 3 ? -1 : 1) * (width / 2 - radius * p[0]);
                const float dy = (k < 2 ? -1 : 1) * (height / 2 - radius * p[1]);
                xs[k * 3 + j] = x + dx * c - dy * s;
                ys[k * 3 + j] = y + dx * s + dy * c;
            }
        JRenderer::GetInstance()->FillPolygon(xs, ys, 12, color);
    }

    void additiveBlend(bool enable)
    {
        JRenderer::GetInstance()->SetTexBlend(BLEND_SRC_ALPHA, enable ? BLEND_ONE : BLEND_ONE_MINUS_SRC_ALPHA);
    }

    //A soft round light
    void renderGlow(float x, float y, float width, float height, PIXEL_TYPE color)
    {
        JQuadPtr glow = WResourceManager::Instance()->GetQuad("stars");
        if (!glow.get())
            return;
        glow->SetColor(color);
        JRenderer::GetInstance()->RenderQuad(glow.get(), x, y, 0, width / glow->mWidth, height / glow->mHeight);
        glow->SetColor(SCREEN_COLOR(255, 255, 255, 255));
    }

    //A piece of a picture, drawn between four corners (top left, top right, bottom right, bottom left), each with its own light
    void drawPiece(JTexture * tex, float tx, float ty, float tw, float th, const float * xs, const float * ys, const PIXEL_TYPE * colors)
    {
        if (!tex || tw <= 0 || th <= 0)
            return;
        JQuad piece(tex, tx, ty, tw, th);
        VertexColor corners[4]; //the renderer wants them from the bottom left, counterclockwise
        for (int i = 0; i < 4; ++i)
        {
            corners[i].x = xs[3 - i];
            corners[i].y = ys[3 - i];
            corners[i].z = 0;
            corners[i].color = colors[3 - i];
        }
        JRenderer::GetInstance()->RenderQuad(&piece, corners);
    }

    //The same, upright
    void drawPiece(JTexture * tex, float tx, float ty, float tw, float th, float x, float y, float width, float height, PIXEL_TYPE color)
    {
        if (width <= 0 || height <= 0)
            return;
        const float xs[4] = { x, x + width, x + width, x };
        const float ys[4] = { y, y, y + height, y + height };
        const PIXEL_TYPE colors[4] = { color, color, color, color };
        drawPiece(tex, tx, ty, tw, th, xs, ys, colors);
    }

    void fillDown(float x, float y, float width, float height, PIXEL_TYPE top, PIXEL_TYPE bottom)
    {
        if (width <= 0 || height <= 0)
            return;
        PIXEL_TYPE colors[4] = { top, top, bottom, bottom };
        JRenderer::GetInstance()->FillRect(x, y, width, height, colors);
    }

    //The bare foil of the inside of a wrapper
    PIXEL_TYPE metal(int alpha, float light)
    {
        int v = (int) (255 * clamp01(light));
        return SCREEN_COLOR(alpha, v * 236 / 255, v * 240 / 255, v);
    }

    void renderRays(float x, float y, float length, float angle, PIXEL_TYPE color)
    {
        JRenderer * r = JRenderer::GetInstance();
        const float halfWidth = (float) M_PI / (kRays * 2.5f);
        for (int i = 0; i < kRays; ++i)
        {
            float a = angle + i * 2 * (float) M_PI / kRays;
            float xs[3] = { x, x + length * cosf(a - halfWidth), x + length * cosf(a + halfWidth) };
            float ys[3] = { y, y + length * sinf(a - halfWidth), y + length * sinf(a + halfWidth) };
            r->FillPolygon(xs, ys, 3, color);
        }
    }
}

const char * const BoosterOpening::kFoilSound = "foil_fanfare.wav"; //empty: silent

PIXEL_TYPE BoosterOpening::rainbow(float at, float alpha)
{
    at = (at - floorf(at)) * 3;
    float part[3];
    for (int i = 0; i < 3; ++i)
    {
        float away = fabsf(at - i);
        if (away > 1.5f) away = 3 - away;
        part[i] = 110 + 145 * clamp01(1.25f - away);
    }
    return fade((int) part[0], (int) part[1], (int) part[2], alpha);
}

BoosterOpening::BoosterOpening(const string& packName, const vector<Pull>& pulls) :
    mPageShown(0), mFilled(false), mPackName(packName), mMeasured(false), mOnlyWrapper(false), mParty(false), mSung(false), mFoil(pulls.size()), mBlank(false), mPulls(pulls), mPackWidth(kPackWidth), mPackHeight(kPackHeight), mCrimpHeight(kCrimpHeight),
    mStage(SEALED), mClock(0), mStageTime(0), mTear(0), mHeldTime(0), mPullTarget(0), mGrip(0), mClassic(options[Options::CLASSICPACKS].number != 0), mCurrent(0), mSeed(0)
{
    if (mPulls.empty())
        mStage = DONE;
    mSeed = (unsigned int) rand(); //no two packs tear along the same line
    findPicture();
    mParty = !options[Options::NOFOILPARTY].number && !options[Options::NOFOILEFFECTS].number;
    int foils = 0;
    for (size_t i = mPulls.size(); i > 0; --i)
        if (mPulls[i - 1].foil)
        {
            mFoil = i - 1;
            ++foils;
        }
    if (foils > 1) //a pack of foils: each one is loaded while the one before it is looked at, and fifteen fanfares are too many
    {
        mFoil = mPulls.size();
        mParty = false;
    }
    WResourceManager * resources = WResourceManager::Instance();
    if (foils)
    {
        if (*kFoilSound) resources->RetrieveSample(kFoilSound);
        resources->RetrieveTempQuad("foil_prism.png");
    }
    keepReady();
}

int BoosterOpening::inkOf(size_t i) const
{
    return mPulls[i].foil && !options[Options::NOFOILEFFECTS].number ? TEXTURE_SUB_FOIL : CACHE_NORMAL;
}

bool BoosterOpening::isParty() const
{
    return mParty && mCurrent < mPulls.size() && mPulls[mCurrent].foil;
}

//A foil is printed in richer inks: another picture than the one of the plain card. It was loaded when the card turned over, and the
//game stood still in the best moment. Now it is loaded before the pack is on the screen, and stays until it is seen: what was used in the last frame is never thrown away
void BoosterOpening::keepReady()
{
    //While the player looks at a card, load the next one so that it turns over smoothly. With a foil that is done before the light
    //gathers: nothing may stop while it shines
    if (mStage == REVEAL && mCurrent + 1 < mPulls.size() && mStageTime > (isParty() ? 0.1f : flipDelay() + flipTime() + 0.1f))
        WResourceManager::Instance()->RetrieveCard(mPulls[mCurrent + 1].card, RETRIEVE_NORMAL, inkOf(mCurrent + 1));
    if (mFoil >= mPulls.size() || mCurrent > mFoil || mStage > REVEAL)
        return;
    WResourceManager::Instance()->RetrieveCard(mPulls[mFoil].card, RETRIEVE_NORMAL, inkOf(mFoil));
}

void BoosterOpening::addBinder(int setId, int have, int total)
{
    BinderView view;
    view.have = have;
    view.total = total;
    const GameStateBinders::Cover cover = GameStateBinders::coverOf(setId);
    view.sheet = cover.sheet;
    view.symbol = cover.symbol;
    for (int i = 0; i < 3; ++i)
    {
        view.dye[i] = cover.dye[i];
        view.ink[i] = cover.ink[i];
    }
    MTGSetInfo * info = setlist.getInfo(setId);
    view.name = info ? info->getName() : setlist[setId];
    mBinders[setId] = view;
}

//booster_LGN.png is the picture of the packs of Legions. A set can have more of them: booster_LGN_2.png, etc.
string BoosterOpening::pictureOf(const string& packName, bool any)
{
    string name = packName.substr(0, packName.find('(')); //"10E Booster (15 Cards)", "ELD & LGN (15 Cards)"
    std::istringstream words(name);
    string set;
    while (words >> set)
    {
        //the files are only looked for. Loading them all to see whether they are there took a moment, and when memory was
        //short it looked as if there were none: the pack came in the blank wrapper
        int count = 0;
        string file = "booster_" + set + ".png", chosen;
        while (JFileSystem::GetInstance()->FileExists(WResourceManager::Instance()->graphicsFile(file)))
        {
            ++count;
            if (count == 1 || (any && rand() % count == 0)) //each has the same chance
                chosen = file;
            if (!any)
                break;
            std::ostringstream next;
            next << "booster_" << set << "_" << count + 1 << ".png";
            file = next.str();
        }
        if (count)
            return chosen;
    }
    return "";
}

void BoosterOpening::findPicture()
{
    mPicture = pictureOf(mPackName, true);

    //Sets that were never sold in packs get an empty wrapper, tinted and labelled here
    if (mPicture.empty() && JFileSystem::GetInstance()->FileExists(WResourceManager::Instance()->graphicsFile(kBlankPicture)))
    {
        mPicture = kBlankPicture;
        mBlank = true;
    }
    measure();
}

//The size of the pack comes from its picture. If there is no room for the picture now, it is asked for again
void BoosterOpening::measure()
{
    JQuadPtr picture = getPicture();
    if (!picture.get())
        return;
    mMeasured = true;
    mPackHeight = kPicturePackHeight;
    mPackWidth = mPackHeight * picture->mWidth / picture->mHeight;
    if (mPackWidth > kPictureMaxWidth)
    {
        mPackHeight *= kPictureMaxWidth / mPackWidth;
        mPackWidth = kPictureMaxWidth;
    }
    mCrimpHeight = mPackHeight * 0.06f;
}

JQuadPtr BoosterOpening::getPicture() const
{
    return mPicture.empty() ? JQuadPtr() : WResourceManager::Instance()->RetrieveTempQuad(mPicture);
}

//How far the strip on top of the pack has been lifted at this distance from the left
float BoosterOpening::getLift(float x) const
{
    float torn = mTear * mPackWidth - x;
    float lift = torn > 0 ? torn * 0.28f : 0;
    return mStage == BURST ? lift + mStageTime * 260 : lift;
}

//How far the pack is into coming apart, once it is open: 0 to 1
float BoosterOpening::burst() const
{
    return mStage == BURST ? clamp01(mStageTime / kBurstTime) : 0;
}

//And how far into falling away from the cards: 0 to 1
float BoosterOpening::leaving() const
{
    const float start = 0.25f;
    const float t = clamp01((burst() - start) / (1 - start));
    return mClassic ? t : t*t*(3-2*t);
}

float BoosterOpening::noise(int i) const
{
    unsigned int n = (unsigned int) i * 374761393u + mSeed * 668265263u;
    n = (n ^ (n >> 13)) * 1274126177u;
    n ^= n >> 16;
    return (n & 0xffff) / 65535.0f;
}

//Foil does not tear straight: the line wanders, and has small teeth. About -4 to 4.
float BoosterOpening::jag(float at) const
{
    const float cells = at / 2.5f;
    const int cell = (int) floorf(cells);
    const float teeth = noise(cell) + (noise(cell + 1) - noise(cell)) * (cells - cell) - 0.5f;
    return 1.6f * sinf(at * 0.11f + mSeed % 7) + 0.9f * sinf(at * 0.37f + mSeed % 5) + 3.0f * teeth;
}

//Where the strip on top is torn off, from the top of the pack, at this distance from its left
float BoosterOpening::tearLine(float x) const
{
    return mCrimpHeight + 1.5f + 0.6f * jag(x);
}

float BoosterOpening::tornTo() const
{
    return mStage == BURST ? mPackWidth : mTear * mPackWidth;
}

//How far the two walls of the pack have come apart at the top
float BoosterOpening::mouth() const
{
    const float b = burst();
    return mStage == BURST ? 1 + 0.3f * easeOut(b / 0.3f) : mTear;
}

//The upper edges of the front wall and of the back wall, from the top of the pack, where the pack is open. Seen a little from
//above, the front one sinks and the back one rises, most in the middle. False where the pack is still closed.
bool BoosterOpening::lips(float x, float& front, float& back) const
{
    const float to = tornTo();
    if (to < 1 || x >= to)
        return false;
    const float shape = sinf((float) M_PI * x / to) * to / mPackWidth * mouth();
    const float line = tearLine(x);
    front = line + 6 * shape;
    back = line - 12 * shape;
    return true;
}

//The first card of the pack: where its middle is and how high it is drawn. It waits inside the pack, comes out of it,
//and ends in the middle of the screen, where it is turned over.
void BoosterOpening::cardPlace(float& x, float& y, float& height) const
{
    const float away = leaving(), grow = away * away * (3 - 2 * away);
    const float inside = (mPackHeight - 2 * mCrimpHeight) * 0.8f;
    float from = kCenterY - mPackHeight / 2 + mCrimpHeight + 8 + inside / 2;
    if (mClassic) from -= 0.5f * inside * easeOut(burst() / 0.5f);
    else
    {
        // Start by drawing the stack up just past the torn lip.
        // Let the wrapper fall away instead of pushing the card off screen.
        const float t = clamp01(burst() / .56f);
        from -= .21f * inside * t*t*(3-2*t);
    }
    height = inside + (250 * kCardZoom - inside) * grow;
    x = kCenterX;
    y = from + (kCenterY - from) * grow;
}

void BoosterOpening::startStage(Stage stage)
{
    mStage = stage;
    mStageTime = 0;
    mHeldTime = 0;
}

void BoosterOpening::Update(float dt, JButton key, bool held)
{
    if (dt > 0.05f) //loading an image can take a while, don't skip the animation because of it
        dt = 0.05f;
    mClock += dt;
    mStageTime += dt;
    mHeldTime = held ? mHeldTime + dt : 0;
    updateSparks(dt);
    if (!mMeasured && mStage == SEALED && mTear == 0 && !mPicture.empty())
        measure();
    keepReady();

    if (key == JGE_BTN_SEC || key == JGE_BTN_MENU)
    {
        startStage(DONE);
        return;
    }

    bool pressed = key == JGE_BTN_OK;
    switch (mStage)
    {
    case SEALED:
        if (!mClassic && mTear == 0 && !mPicture.empty())
        {
            if (mGrip <= 0)
            {
                JGE * engine = JGE::GetInstance();
                mTilt.update(dt, engine->GetAnalogX(), engine->GetAnalogY());
                if (pressed && mStageTime >= kPackEnterTime) mGrip = kGripTime;
            }
            else if (pressed)
            {
                // A second tap during the grip still advances the tear.
                mPullTarget = clamp01(mPullTarget + kTearPerPress);
            }
            if (mGrip > 0)
            {
                mGrip = std::max(0.f, mGrip - dt);
                if (mGrip > 0) break;
                pressed = true; //retain even a short tap while the pack levels
            }
        }
        updateTear(dt, pressed, held);
        break;
    case BURST:
        if (mStageTime > kBurstTime && mOnlyWrapper)
            startStage(DONE);
        else if (mStageTime > kBurstTime)
        {
            startStage(REVEAL);
            playFlip();
        }
        break;
    case REVEAL:
        updateReveal(dt, pressed, held);
        break;
    case SETTLE:
        if (pressed || mStageTime > (mPulls.back().toBinder ? kSettleTime : (mBinders.empty() ? kFlyTime + 0.1f : kSettleTime - 0.35f)))
            startStage(DONE);
        break;
    case DONE:
        break;
    }

    //the tenth new card turns a page of the binder; the last card of a set makes it shine
    if (!mClassic && mStage >= REVEAL && mStage != DONE)
    {
        int inBinder = 0;
        std::map<int, int> added;
        for (size_t i = 0; i < mLeft.size(); ++i)
            if (mPulls[i].toBinder)
            {
                ++inBinder;
                if (flown(i) >= 1) ++added[mPulls[i].card->setId];
            }
        const int page = inBinder ? (inBinder - 1) / 9 : 0;
        if (page != mPageShown)
        {
            mPageShown = page;
            WResourceManager::Instance()->PlaySample("page_turn.wav");
        }
        for (std::map<int, int>::iterator it = added.begin(); it != added.end() && !mFilled; ++it)
        {
            const BinderView& binder = mBinders[it->first];
            if (binder.total > 0 && binder.have + it->second >= binder.total)
            {
                mFilled = true;
                addSparks(kBinderX + kBinderWidth / 2, kBinderY + kBinderHeight / 2, 40, 170, fade(255, 214, 110, 1));
                WResourceManager::Instance()->PlaySample(kRareSound);
            }
        }
    }
}

void BoosterOpening::updateTear(float dt, bool pressed, bool held)
{
    if (mStageTime < kPackEnterTime)
        return;

    if (pressed)
    {
        if (mTear == 0)
            WResourceManager::Instance()->PlaySample(kTearSound);
        if (mClassic) mTear += kTearPerPress;
        else mPullTarget = clamp01(mPullTarget + kTearPerPress);
    }
    else if (held && mTear > 0)
    {
        if (mClassic) mTear += dt / kTearTime;
        else mPullTarget = clamp01(mPullTarget + dt / .61f);
    }
    if (!mClassic && mTear < mPullTarget)
    {
        // Tap or hold sets the destination. Let the seal resist at its
        // corners and release faster through the middle, even on a tap.
        const float speed = 1.64f + 1.32f * sinf(mTear * (float)M_PI);
        mTear = std::min(mPullTarget, mTear + speed * dt);
    }

    if (mClassic && (pressed || (held && mTear > 0)))
    {
        //sparks where the foil gives way
        const float x = kCenterX + mPackWidth * (mTear - 0.5f), y = kCenterY - mPackHeight / 2 + mCrimpHeight;
        addSparks(x, y, 2, 70, rarityColor(mPulls.back().card, 1));
    }

    if (mTear >= 1)
    {
        mTear = 1;
        startStage(BURST);
        if (mClassic) addSparks(kCenterX, kCenterY - mPackHeight / 2 + mCrimpHeight, 24, 150, rarityColor(mPulls.back().card, 1));
    }
}

float BoosterOpening::flipDelay() const
{
    if (isParty()) return kPartyDelay;
    //the card before it has to be out of the way first
    return isSpecial(mPulls[mCurrent].card) ? 0.55f : (mClassic ? 0 : 0.13f);
}

float BoosterOpening::flipTime() const
{
    return isParty() ? kPartyFlip : isSpecial(mPulls[mCurrent].card) ? 0.35f : 0.22f;
}

bool BoosterOpening::isFaceUp() const
{
    return mStageTime >= flipDelay() + flipTime();
}

void BoosterOpening::updateReveal(float dt, bool pressed, bool held)
{
    const MTGCard * card = mPulls[mCurrent].card;
    const float halfWay = flipDelay() + flipTime() / 2;
    const bool turned = mStageTime >= halfWay && mStageTime - dt < halfWay;
    if (isParty())
    {
        if (!mSung && mStageTime >= kPartySong)
        {
            mSung = true;
            if (*kFoilSound) WResourceManager::Instance()->PlaySample(kFoilSound);
        }
        if (turned)
            for (int i = 0; i < 8; ++i)
                addSparks(kCenterX, kCenterY, 8, 230, rainbow(i / 8.0f, 1));
    }
    else if (isSpecial(card) && turned)
    {
        WResourceManager::Instance()->PlaySample(kRareSound);
        addSparks(kCenterX, kCenterY, 36, 190, rarityColor(card, 1));
    }

    if (!isFaceUp())
    {
        if (pressed) //the player is in a hurry
            mStageTime = std::max(mStageTime, flipDelay());
        return;
    }

    //Holding the button goes through the pack, but the best cards wait for the player
    bool autoAdvance = held && mHeldTime > kAutoAdvanceDelay && !isSpecial(card) && !mPulls[mCurrent].foil;
    if (pressed || autoAdvance)
        nextCard();
}

void BoosterOpening::nextCard()
{
    mLeft.push_back(mClock);
    if (mCurrent + 1 >= mPulls.size())
    {
        startStage(mClassic ? DONE : SETTLE);
        return;
    }
    ++mCurrent;
    mStageTime = 0;
    mSung = false;
    playFlip();
}

void BoosterOpening::addSparks(float x, float y, int count, float speed, PIXEL_TYPE color)
{
    for (int i = 0; i < count && mSparks.size() < kMaxSparks; ++i)
    {
        float angle = randomUnit() * 2 * (float) M_PI;
        float v = speed * (0.3f + 0.7f * randomUnit());
        Spark s = { x, y, v * cosf(angle), v * sinf(angle) - speed * 0.3f, 0, 0.35f + 0.5f * randomUnit(), color };
        mSparks.push_back(s);
    }
}

void BoosterOpening::updateSparks(float dt)
{
    for (size_t i = 0; i < mSparks.size();)
    {
        Spark& s = mSparks[i];
        s.age += dt;
        if (s.age >= s.life)
        {
            s = mSparks.back();
            mSparks.pop_back();
            continue;
        }
        s.vy += 220 * dt; //gravity
        s.x += s.vx * dt;
        s.y += s.vy * dt;
        ++i;
    }
}

void BoosterOpening::Render()
{
    JRenderer::GetInstance()->FillRect(0, 0, SCREEN_WIDTH_F, SCREEN_HEIGHT_F, SCREEN_COLOR(215, 8, 8, 14));

    switch (mStage)
    {
    case SEALED:
    {
        float enter = easeOut(mStageTime / kPackEnterTime);
        float hover = 3 * sinf(mClock * 2.2f) * (1 - clamp01(mTear * 4));
        renderPack(kCenterY - (1 - enter) * 240 + hover, 1);
        break;
    }
    case BURST:
    {
        //the first card comes out of the pack, and the pack falls away from it
        float t = burst(), away = leaving();
        renderStack();
        renderPack(kCenterY + 300 * away * away, 1 - away);
        additiveBlend(true);
        float flash = (mClassic ? 1.f : .055f) * (1 - clamp01(t * 1.6f));
        renderGlow(kCenterX, kCenterY - 40, 520, 420, rarityColor(mPulls.back().card, flash));
        additiveBlend(false);
        break;
    }
    case REVEAL:
        if (mClassic)
        {
            renderStack();
            renderRevealedCards();
            renderCurrentCard();
            break;
        }
        renderKept();
        renderStack();
        renderBinder();
        renderCurrentCard();
        renderFlights();
        break;
    case SETTLE:
        renderKept();
        renderBinder();
        renderFlights();
        break;
    case DONE:
        return;
    }

    renderSparks();
    renderHelp();
}

// Project once. Reuse the photograph's alpha for both
// lighting and silhouette, so transparent corners stay transparent.
void BoosterOpening::drawWrapper(JQuad * photo, float x, float y, float w, float h,
                                 const int * tint, const InspectTilt& tilt, float weight)
{
    const PackSurface shape(w, h, tilt, weight);
    const int cols = 10, rows = 4;
    PackSurface::Point grid[rows+1][cols+1];
    for (int j = 0; j <= rows; ++j)
        for (int i = 0; i <= cols; ++i)
            grid[j][i] = shape.at((float)i/cols, (float)j/rows);

    // Use the projected outline for the shadow and the narrow sealed edge.
    // Both reuse the alpha of the original cut-out.
    for (int layer = 0; layer < 2; ++layer)
    {
        float xs[4], ys[4];
        PIXEL_TYPE colors[4];
        for (int k = 0; k < 4; ++k)
        {
            const PackSurface::Point& p = grid[k>=2 ? rows : 0][k==1 || k==2 ? cols : 0];
            xs[k] = x + p.x + (layer ? -4*tilt.x*weight : 3);
            ys[k] = y + p.y + (layer ? 3*tilt.y*weight : 5);
            colors[k] = layer ? fade(89,81,75,.96f*weight) : fade(0,0,0,.36f*weight);
        }
        drawPiece(photo->mTex,0,0,photo->mWidth,photo->mHeight,xs,ys,colors);
    }
    const float tw = photo->mWidth / cols, th = photo->mHeight / rows;
    for (int pass = 0; pass < 2; ++pass)
    {
        if (pass) additiveBlend(true);
        for (int j = 0; j < rows; ++j)
            for (int i = 0; i < cols; ++i)
            {
                float xs[4], ys[4];
                PIXEL_TYPE colors[4];
                for (int k = 0; k < 4; ++k)
                {
                    const PackSurface::Point& p = grid[j+(k>=2)][i+(k==1 || k==2)];
                    xs[k] = x + p.x;
                    ys[k] = y + p.y;
                    colors[k] = pass ? fade(239,247,255,p.spec) :
                        SCREEN_COLOR(255,(int)(tint[0]*p.shade),(int)(tint[1]*p.shade),(int)(tint[2]*p.shade));
                }
                drawPiece(photo->mTex, i*tw, j*th, tw, th, xs, ys, colors);
            }
    }
    additiveBlend(false);
}

void BoosterOpening::renderPack(float y, float alpha)
{
    JRenderer * r = JRenderer::GetInstance();
    const MTGCard * best = mPulls.back().card;
    const float left = kCenterX - mPackWidth / 2;
    //letters are drawn on whole pixels: a wrapper with letters on it moves by whole pixels too, or they slide on it
    const float top = mBlank ? floorf(y - mPackHeight / 2 + 0.5f) : y - mPackHeight / 2;
    const int a = (int) (255 * clamp01(alpha));

    JQuadPtr picture = getPicture();
    if (picture.get())
    {
        int tint[3] = { 255, 255, 255 };
        if (mBlank) //the wrapper is drawn in greys
            for (int i = 0; i < 3; ++i)
                tint[i] = std::min(255, getFoil()[i] * 5 / 4 + 14);
        if (mStage == SEALED && mTear <= 0)
        {
            if (!mClassic)
            {
                const float t = mGrip > 0 ? mGrip / kGripTime : 1.f;
                drawWrapper(picture.get(), kCenterX, top + mPackHeight/2, mPackWidth, mPackHeight,
                            tint, mTilt, t*t*(3-2*t));
                if (mBlank) renderPackLabel(left, top, a);
                return;
            }
            //untouched: the picture as it is
            drawPiece(picture->mTex, 0, 0, picture->mWidth, picture->mHeight, left, top, mPackWidth, mPackHeight, SCREEN_COLOR(a, tint[0], tint[1], tint[2]));
            if (mBlank)
                renderPackLabel(left, top, a);
        }
        else
            renderOpenTop(picture.get(), left, top, a, tint);
    }
    else
    {
        if (mStage == BURST)
            renderFirstCard(left, top, false);
        renderPlainPack(left, top, a);
    }

    //A reflection sways slowly across the foil, as when the pack is tilted in the light. It goes out as the pack is opened.
    additiveBlend(true);
    if (picture.get())
    {
        if (mClassic && mStage == SEALED && mTear < 0.33f)
            renderGlare(picture.get(), left, top, (int) (a * (1 - mTear * 3)));
    }
    else
    {
        const float sheen = fmodf(mClock * 0.55f, 1.6f) * (mPackWidth + 80) - 60;
        const int kSlices = 43;
        const float sliceHeight = (mPackHeight - mCrimpHeight) / kSlices;
        for (int i = 0; i < kSlices; ++i)
        {
            float from = std::max(2.0f, sheen - i * 1.1f);
            float to = std::min(mPackWidth - 2, sheen - i * 1.1f + 26);
            if (to > from)
                r->FillRect(left + from, top + mCrimpHeight + i * sliceHeight, to - from, sliceHeight, SCREEN_COLOR(a / 8, 255, 255, 255));
        }
    }
    additiveBlend(false);

    //Light comes out of the opening, and its color hints at the best card
    if (mTear > 0 && mClassic)
    {
        additiveBlend(true);
        float width = mPackWidth * mTear;
        float flicker = 0.8f + 0.2f * sinf(mClock * 37);
        if (!picture.get())
        {
            renderGlow(left + width / 2, top + mCrimpHeight, width * 1.5f + 20, 70 * flicker, rarityColor(best, 0.9f * alpha));
            r->FillRect(left, top + mCrimpHeight - 1, width, 2, fade(255, 255, 255, alpha));
        }
        else //fainter: the inside of the pack is to be seen
            renderGlow(left + width / 2, top + mCrimpHeight - 6, width * 1.5f + 20, 64 * flicker, rarityColor(best, 0.4f * alpha));
        additiveBlend(false);
    }
}

//The inside of the pack, seen through its open top in one column: the bare foil of the back wall, in the light at its edge
//and dark further down, and the edges of the cards.
void BoosterOpening::renderInside(float x, float y, float width, float height, float across, int a)
{
    if (height < 0.4f)
        return;
    JRenderer * r = JRenderer::GetInstance();
    //darker towards the sides, where the walls meet, with the streaks of light that metal has
    const float light = (0.5f + 0.5f * sinf((float) M_PI * clamp01(across / mPackWidth))) * (0.84f + 0.16f * sinf(across * 0.5f + mSeed % 9));
    fillDown(x, y, width, height, metal(a, 0.92f * light), metal(a, 0.2f * light));
    //the cards, seen from above: a pale band of edges at the bottom of the opening, in the shadow of the front wall
    if (height > 6 && across > 0.1f * mPackWidth && across < 0.9f * mPackWidth)
    {
        const float band = std::min(5.0f, height * 0.4f), from = floorf(y + height - band);
        r->FillRect(x, from - 1, width, 1, SCREEN_COLOR(a * 170 / 255, 12, 11, 10));
        fillDown(x, from, width, y + height - from, SCREEN_COLOR(a, 226, 220, 204), SCREEN_COLOR(a, 150, 145, 134));
        for (float line = from + 2; line < y + height - 0.6f; line += 2)
            r->FillRect(x, line, width, 1, SCREEN_COLOR(a * 70 / 255, 40, 36, 30));
    }
}

//The first card, back up. Inside the pack it is hidden by the front wall, up to the edge of that wall.
void BoosterOpening::renderFirstCard(float left, float top, bool behindFront)
{
    JQuadPtr back = WResourceManager::Instance()->GetQuad(kGenericCardID);
    if (!back.get())
        return;
    float bx, by, bw, bh, cx, cy, height;
    back->GetTextureRect(&bx, &by, &bw, &bh);
    cardPlace(cx, cy, height);
    const float width = height * bw / bh, x0 = cx - width / 2, y0 = cy - height / 2;
    const PIXEL_TYPE white = SCREEN_COLOR(255, 255, 255, 255);
    if (!behindFront && !mClassic)
    {
        renderBack(cx, cy, height, 0, 1);
        return;
    }
    if (!behindFront)
    {
        drawPiece(back->mTex, bx, by, bw, bh, x0, y0, width, height, white);
        return;
    }
    const float kSlice = 6;
    for (float x = 0; x < width; x += kSlice)
    {
        const float w = std::min(kSlice, width - x), across = x0 + x + w / 2 - left;
        float bottom = y0 + height, front = 0, backLip = 0;
        if (across >= 0 && across <= mPackWidth)
            bottom = std::min(bottom, top + (lips(across, front, backLip) ? front : 0));
        if (bottom > y0 && !mClassic)
        {
            //the same back as on the pile: its picture inside a black border
            const float border = width * kBackBorder;
            const float from = std::max(x, border), to = std::min(x + w, width - border), low = std::min(bottom, y0 + height - border);
            const float corner = std::max(0.0f, std::max(border - x, x + w - (width - border))) * 0.6f; //round corners
            JRenderer::GetInstance()->FillRect(x0 + x, y0 + corner, w, bottom - y0 - corner, SCREEN_COLOR(255, 14, 12, 11));
            if (to > from && low > y0 + border)
                drawPiece(back->mTex, bx + (from - border) / (width - 2 * border) * bw, by, (to - from) / (width - 2 * border) * bw,
                    (low - y0 - border) / (height - 2 * border) * bh, x0 + from, y0 + border, to - from, low - y0 - border, white);
        }
        else if (bottom > y0)
            drawPiece(back->mTex, bx + x / width * bw, by, w / width * bw, (bottom - y0) / height * bh, x0 + x, y0, w, bottom - y0, white);
    }
}

//A pack whose top is being torn off
void BoosterOpening::renderOpenTop(JQuad * picture, float left, float top, int a, const int * tint)
{
    JRenderer * r = JRenderer::GetInstance();
    JTexture * tex = picture->mTex;
    const float scale = mPackHeight / picture->mHeight;
    const float band = mCrimpHeight + 12; //what is above this is drawn in columns
    const PIXEL_TYPE color = SCREEN_COLOR(a, tint[0], tint[1], tint[2]);
    float front = 0, back = 0;

    drawPiece(tex, 0, band / scale, picture->mWidth, picture->mHeight - band / scale, left, top + band, mPackWidth, mPackHeight - band, color);

    for (float x = 0; x < mPackWidth; x += kColumn)
    {
        const float w = std::min(kColumn, mPackWidth - x);
        if (lips(x + w / 2, front, back))
            renderInside(left + x, top + back, w, front - back, x + w / 2, a);
    }

    //the cards come out between the two walls
    if (mStage == BURST)
        renderFirstCard(left, top, true);

    for (float x = 0; x < mPackWidth; x += kColumn)
    {
        const float w = std::min(kColumn, mPackWidth - x);
        if (!lips(x + w / 2, front, back))
            drawPiece(tex, x / scale, 0, w / scale, band / scale, left + x, top, w, band, color);
        else
        {
            drawPiece(tex, x / scale, front / scale, w / scale, (band - front) / scale, left + x, top + front, w, band - front, color);
            if (!mClassic)
            {
                const float bend = clamp01((front-back)/16);
                fillDown(left+x, top+front, w, 2+6*bend, fade(8,6,16,.48f*bend*a/255), fade(8,6,16,0));
                const float distance = (x-tornTo()+6)/9;
                const float shine = .51f + .43f/(1+distance*distance);
                r->FillRect(left+x, top+front-.65f, w, 1.3f, metal(a,shine));
            }
            else
                r->FillRect(left + x, top + front - 0.6f, w, 1.2f, metal(a * 200 / 255, 0.95f));
        }
    }

    if (mBlank)
        renderPackLabel(left, top, a);
    renderStrip(picture, left, top, a, tint);
}

//The strip that is torn off the top. It stays whole: it swings up around the place where the foil is still tearing, and
//turns over towards its free end, so that the bare inside shows. Then it flies off.
void BoosterOpening::renderStrip(JQuad * picture, float left, float top, int a, const int * tint)
{
    const float to = tornTo(), b = burst();
    const int alpha = (int) (a * (1 - clamp01(b * 1.8f)));
    if (to < 1 || alpha <= 0)
        return;
    const float scale = mPackHeight / picture->mHeight;
    // Limit the lift so the free end stays on the short PSP screen.
    const float swing = mClassic ? .25f + .5f*mTear + 2*b :
        .11f + 15.f / (to + 26.f) - 2.3f*b;
    const float twist = mClassic ? 2.3f*mTear + 1.2f*b : 3.4f*mTear + 2.6f*b;
    JQuadPtr bare = mBlank ? JQuadPtr() : WResourceManager::Instance()->RetrieveTempQuad(kBlankPicture);
    JQuad * inside = mBlank ? picture : bare.get();
    float ix = 0, iy = 0, iw = 0, ih = 0;
    if (inside)
        inside->GetTextureRect(&ix, &iy, &iw, &ih);

    //it hangs on where the last open column ends
    const float hinge = std::min(mPackWidth, kColumn * ceilf((to - kColumn / 2) / kColumn));
    float px = left + hinge + 80 * b, py = top + tearLine(to) - 60 * b + 330 * b * b;
    if (!mClassic)
    {
        px = left + hinge - 270*b;
        py = top + tearLine(to) - 48*b + 360*b*b;
    }
    float angle = 0, turned = 0;
    const float kStep = 3;
    for (float s = 0; s < to; s += kStep)
    {
        const float s1 = std::min(s + kStep, to);
        const float angle1 = swing * (1 - expf(-s1 / 30)), turned1 = twist * (1 - expf(-s1 / 60));
        const float mid = (angle + angle1) / 2;
        const float px1 = px - cosf(mid) * (s1 - s), py1 = py - sinf(mid) * (s1 - s);
        const float h0 = tearLine(to - s) * cosf(turned), h1 = tearLine(to - s1) * cosf(turned1);
        const float xs[4] = { px1 + sinf(angle1) * h1, px + sinf(angle) * h0, px, px1 };
        const float ys[4] = { py1 - cosf(angle1) * h1, py - cosf(angle) * h0, py, py1 };
        if (h0 + h1 >= 0)
        {
            //its printed side, darker as it turns away
            const float l0 = 1 - 0.45f * (1 - cosf(turned)), l1 = 1 - 0.45f * (1 - cosf(turned1));
            const PIXEL_TYPE c0 = SCREEN_COLOR(alpha, (int) (tint[0] * l0), (int) (tint[1] * l0), (int) (tint[2] * l0));
            const PIXEL_TYPE c1 = SCREEN_COLOR(alpha, (int) (tint[0] * l1), (int) (tint[1] * l1), (int) (tint[2] * l1));
            const PIXEL_TYPE colors[4] = { c1, c0, c0, c1 };
            drawPiece(picture->mTex, (to - s1) / scale, 0, (s1 - s) / scale, tearLine(to - (s + s1) / 2) / scale, xs, ys, colors);
        }
        else if (inside)
        {
            const PIXEL_TYPE c0 = metal(alpha, 0.5f + 0.5f * fabsf(cosf(turned))), c1 = metal(alpha, 0.5f + 0.5f * fabsf(cosf(turned1)));
            const PIXEL_TYPE colors[4] = { c1, c0, c0, c1 };
            drawPiece(inside->mTex, ix + (to - s1) / mPackWidth * iw, iy, (s1 - s) / mPackWidth * iw, 0.06f * ih, xs, ys, colors);
        }
        px = px1;
        py = py1;
        angle = angle1;
        turned = turned1;
    }
}

//The glare on the foil: the picture of the pack itself, added to the screen once more where the light falls, so that it
//has the outline of the pack and reaches from its top edge to its bottom edge. Across the band the light swells and
//fades without a step (each piece is drawn with a different strength at its two ends); the band leans, and sways.
void BoosterOpening::renderGlare(JQuad * picture, float left, float top, int a)
{
    //how strong the light is across the band: from one edge (-1) through the middle (0) to the other edge (1)
    static const float kAt[] = { -1.0f, -0.62f, -0.3f, -0.1f, 0.0f, 0.1f, 0.3f, 0.62f, 1.0f };
    static const float kLight[] = { 0.0f, 0.08f, 0.27f, 0.5f, 0.58f, 0.5f, 0.27f, 0.08f, 0.0f };
    const int kPieces = 8;
    const float kLean = 0.32f, kRow = 5.0f;

    JRenderer * r = JRenderer::GetInstance();
    const float scale = mPackHeight / picture->mHeight;
    const float half = mPackWidth * 0.62f;
    const float middle = left + mPackWidth * (0.5f + 0.72f * sinf(mClock * 0.65f));
    //while the strip is being torn off it is no longer where the picture has it: the light stays on the rest
    const float from = (mTear > 0 || mStage == BURST) ? mCrimpHeight : 0;
    JQuad piece(picture->mTex, 0, 0, 1, 1);

    for (float y = from; y < mPackHeight; y += kRow)
    {
        const float height = std::min(kRow, mPackHeight - y);
        const float center = middle - (y + height / 2 - mPackHeight / 2) * kLean;
        for (int i = 0; i < kPieces; ++i)
        {
            float x0 = center + half * kAt[i], x1 = center + half * kAt[i + 1];
            float l0 = kLight[i], l1 = kLight[i + 1];
            //cut at the sides of the pack, with the strength the light has there
            if (x0 < left) { if (x1 <= left) continue; l0 += (l1 - l0) * (left - x0) / (x1 - x0); x0 = left; }
            if (x1 > left + mPackWidth) { if (x0 >= left + mPackWidth) continue; l1 = l0 + (l1 - l0) * (left + mPackWidth - x0) / (x1 - x0); x1 = left + mPackWidth; }
            if (x1 - x0 < 0.05f) continue;
            piece.SetTextureRect((x0 - left) / scale, y / scale, (x1 - x0) / scale, height / scale);
            const PIXEL_TYPE c0 = SCREEN_COLOR((int) (a * l0), 255, 255, 255), c1 = SCREEN_COLOR((int) (a * l1), 255, 255, 255);
            VertexColor corners[4]; //bottom left, bottom right, top right, top left
            corners[0].x = x0; corners[0].y = top + y + height; corners[0].z = 0; corners[0].color = c0;
            corners[1].x = x1; corners[1].y = top + y + height; corners[1].z = 0; corners[1].color = c1;
            corners[2].x = x1; corners[2].y = top + y; corners[2].z = 0; corners[2].color = c1;
            corners[3].x = x0; corners[3].y = top + y; corners[3].z = 0; corners[3].color = c0;
            r->RenderQuad(&piece, corners);
        }
    }
}

//Every set gets its own shade of foil
const int * BoosterOpening::getFoil() const
{
    return foilOf(mPackName);
}

const int * BoosterOpening::foilOf(const string& packName)
{
    const string& mPackName = packName;
    static const int kFoils[][3] = { { 46, 74, 132 }, { 128, 44, 44 }, { 38, 104, 74 }, { 96, 58, 128 }, { 134, 92, 38 }, { 44, 98, 112 } };
    unsigned int hash = 0;
    for (size_t i = 0; i < mPackName.size(); ++i)
        hash = hash * 31 + (unsigned char) mPackName[i];
    return kFoils[hash % (sizeof(kFoils) / sizeof(kFoils[0]))];
}

//Used when there is no picture at all, not even the empty wrapper
void BoosterOpening::renderPlainPack(float left, float top, int a)
{
    JRenderer * r = JRenderer::GetInstance();
    const int * foil = getFoil();

    //Wrapper: vertical folds of light and dark
    const int kFolds = 31;
    const float foldWidth = mPackWidth / kFolds;
    for (int i = 0; i < kFolds; ++i)
    {
        float light = 0.75f + 0.45f * sinf(i * 2.5f * (float) M_PI / kFolds + 0.6f);
        r->FillRect(left + i * foldWidth, top + mCrimpHeight, foldWidth, mPackHeight - mCrimpHeight,
                    SCREEN_COLOR(a, (int) (foil[0] * light), (int) (foil[1] * light), (int) (foil[2] * light)));
    }

    renderPackLabel(left, top, a);

    //Crimped edges. The top one peels off as the pack is torn.
    for (float x = 0; x < mPackWidth; x += kRibWidth)
    {
        bool odd = ((int) (x / kRibWidth)) % 2 == 1;
        float light = odd ? 1.35f : 0.95f;
        PIXEL_TYPE color = SCREEN_COLOR(a, std::min(255, (int) (foil[0] * light + 25)), std::min(255, (int) (foil[1] * light + 25)),
                                std::min(255, (int) (foil[2] * light + 25)));
        r->FillRect(left + x, top + mPackHeight - 10, kRibWidth, 10, color);

        float lift = getLift(x);
        r->FillRect(left + x - lift * 0.15f, top - lift, kRibWidth, mCrimpHeight, color);
    }
}

const float BoosterOpening::kHeight = kPicturePackHeight;

void BoosterOpening::renderPackLabel(float left, float top, int a)
{
    //The picture is taken from the first card, which is always one of the least rare
    drawLabel(mPackName, mPulls.front().card, left + mPackWidth / 2, top + mCrimpHeight, mPackWidth, 1, a);
}

//What a pack without a picture says: the logo, a picture of one of its cards (where there is none, and in the
//shop, the letters of the set) and the name of the set. top is below the crimped edge
void BoosterOpening::drawLabel(const string& packName, MTGCard * card, float x, float top, float width, float scale, int a)
{
    JRenderer * r = JRenderer::GetInstance();
    WResourceManager * resources = WResourceManager::Instance();

    //The logo of the game, as the theme draws it
#if defined (PSP)
    JQuadPtr logo = resources->RetrieveTempQuad("pspmenutitle.png");
#else
    JQuadPtr logo = resources->RetrieveTempQuad("menutitle.png");
#endif
    const float logoTop = top + 5 * scale;
    if (logo.get())
    {
        const float size = std::min((width - 14) / logo->mWidth, 72 * scale / logo->mHeight); //these pictures have wide margins
        JQuad quad(logo->mTex, 0, 0, logo->mWidth, logo->mHeight);
        quad.SetColor(SCREEN_COLOR(a, 255, 255, 255));
        r->RenderQuad(&quad, x - quad.mWidth * size / 2, logoTop + 21 * scale - quad.mHeight * size / 2, 0, size, size);
    }

    //The name of the set, or what the shop calls the pack if it has cards of several sets
    string name = packName, count; //"10E Booster (15 Cards)"
    const size_t details = name.find('(');
    if (details != string::npos)
    {
        count = name.substr(details + 1, name.find(')') - details - 1);
        name = name.substr(0, details);
    }
    string letters = name.substr(0, name.find(' '));
    const int set = setlist.findSet(letters);
    const bool mixed = name.find('&') != string::npos;
    if (set >= 0 && !mixed && setlist.getInfo(set))
        name = setlist.getInfo(set)->getName();
    else if (mixed)
        letters = name;
    else
        letters = "?";

    const float artTop = logoTop + 44 * scale;
    const float artHeight = 84 * scale, artWidth = width - 10;
    JQuadPtr picture = card ? resources->RetrieveCard(card) : JQuadPtr();
    if (picture.get() && picture->mHeight > picture->mWidth)
    {
        JQuad art(picture->mTex, picture->mWidth * 0.1f, picture->mHeight * 0.13f, picture->mWidth * 0.8f, picture->mHeight * 0.4f);
        art.SetColor(SCREEN_COLOR(a, 255, 255, 255));
        r->RenderQuad(&art, x - artWidth / 2, artTop, 0, artWidth / art.mWidth, artHeight / art.mHeight);
    }
    else
    {
        r->FillRect(x - artWidth / 2, artTop, artWidth, artHeight, SCREEN_COLOR(a * 2 / 5, 0, 0, 0));
        WFont * large = resources->GetWFont(Fonts::MENU_FONT);
        large->SetColor(SCREEN_COLOR(a, 255, 240, 190));
        large->SetScale(1);
        const float size = std::min(1.9f * scale, (artWidth - 12) / (large->GetStringWidth(letters.c_str()) + 1));
        large->SetScale(size);
        large->DrawString(letters, x, artTop + (artHeight - large->GetHeight() * size) / 2, JGETEXT_CENTER);
        large->SetScale(1);
    }
    r->DrawRect(x - artWidth / 2, artTop, artWidth, artHeight, SCREEN_COLOR(a, 235, 215, 150));

    WFont * font = resources->GetWFont(Fonts::MAIN_FONT);
    font->SetColor(SCREEN_COLOR(a, 255, 240, 190));
    font->SetScale(1);
    font->SetScale(std::min(1.2f * scale, (width - 12) / (font->GetStringWidth(name.c_str()) + 1)));
    font->DrawString(name, x, artTop + artHeight + 8 * scale, JGETEXT_CENTER);
    font->SetScale(std::max(0.9f, scale));
    font->SetColor(SCREEN_COLOR(a * 3 / 4, 255, 255, 255));
    font->DrawString(_(count), x, artTop + artHeight + 25 * scale, JGETEXT_CENTER);
    font->SetScale(1);
}

//The cards that are still to be revealed
void BoosterOpening::renderStack()
{
    JQuadPtr back = WResourceManager::Instance()->GetQuad(kGenericCardID);
    size_t first = mStage == REVEAL ? mCurrent + 1 : 1;
    if (!back.get() || first >= mPulls.size())
        return;

    if (!mClassic)
    {
        //the whole pack lies in the middle, face down: the card on top is the one being turned over
        if (mStage == BURST)
        {
            float x, y, height;
            cardPlace(x, y, height);
            const float away = leaving();
            renderPile(1, x, y, height, away * away * (3 - 2 * away));
        }
        else
        {
            float x, y;
            pilePlace(mPulls.size() - 1 - mCurrent, x, y);
            renderPile(first, x, y, 250 * kCardZoom, 1);
        }
        return;
    }

    int left = (int) (mPulls.size() - first);
    const float scale = 92.0f / back->mHeight;
    const float fly = !mClassic && mStage == BURST ? 1 - easeOut((burst()-.33f)/.57f) : 0;
    if (fly >= 1) return;
    const float x = SCREEN_WIDTH_F - 56 - 172*fly;
    for (int i = std::min(left, 8) - 1; i >= 0; --i)
        JRenderer::GetInstance()->RenderQuad(back.get(), x + i * 1.5f, kCenterY - i * 1.5f, 0, scale, scale);

    if (fly > 0) return;
    std::ostringstream text;
    text << left << " " << _("left");
    WFont * font = WResourceManager::Instance()->GetWFont(Fonts::MAIN_FONT);
    font->SetColor(SCREEN_COLOR(255, 255, 255, 255));
    font->DrawString(text.str(), x, kCenterY + 54, JGETEXT_CENTER);
}

//Where the card on top of the pile lies, with so many cards below it: the pile stands on the table and gets lower
void BoosterOpening::pilePlace(size_t below, float& x, float& y) const
{
    const float height = std::min((int) below, kMaxPile) - kMaxPile * 0.5f;
    x = kCenterX - height * kPileX;
    y = kCenterY - height * kPileY;
}

//The back of a card inside its black border, as on the real cards
void BoosterOpening::renderBack(float x, float y, float height, float turn, float squeeze)
{
    JQuadPtr back = WResourceManager::Instance()->GetQuad(kGenericCardID);
    if (!back.get())
        return;
    float bx, by, bw, bh;
    back->GetTextureRect(&bx, &by, &bw, &bh);
    const float width = height * bw / bh, border = width * kBackBorder;
    cardShape(x, y, width * squeeze, height, turn, SCREEN_COLOR(255, 14, 12, 11));
    const float c = cosf(turn), s = sinf(turn), w = (width / 2 - border) * squeeze, h = height / 2 - border;
    static const float sx[4] = { -1, 1, 1, -1 }, sy[4] = { -1, -1, 1, 1 };
    float xs[4], ys[4];
    PIXEL_TYPE colors[4];
    for (int i = 0; i < 4; ++i)
    {
        xs[i] = x + sx[i] * w * c - sy[i] * h * s;
        ys[i] = y + sx[i] * w * s + sy[i] * h * c;
        colors[i] = SCREEN_COLOR(255, 255, 255, 255);
    }
    drawPiece(back->mTex, bx, by, bw, bh, xs, ys, colors);
}

//The cards from "first" on, face down. (x, y) is the middle of the card that lies on top of them. No two lie quite straight.
void BoosterOpening::renderPile(size_t first, float x, float y, float height, float spread)
{
    JQuadPtr back = WResourceManager::Instance()->GetQuad(kGenericCardID);
    const int below = std::min((int) (mPulls.size() - first), kMaxPile);
    if (!back.get() || below <= 0)
        return;
    const float width = height * back->mWidth / back->mHeight;
    const float baseX = x + below * kPileX * spread, baseY = y + below * kPileY * spread;
    //its shadow on the table: dark where it stands, soft around
    for (int i = 3; i >= 0; --i)
        cardShape(baseX + 2 + 1.5f * i, baseY + 3 + 2 * i, width + 3 * i, height + 3 * i, 0, SCREEN_COLOR((int) (48 * spread), 0, 0, 0));

    for (int i = below; i >= 1; --i)
    {
        const size_t card = first + i - 1;
        const float turn = (noise(500 + (int) card) - 0.5f) * 0.014f * spread;
        const float cx = x + (i * kPileX + (noise(600 + (int) card) - 0.5f) * 2.0f) * spread;
        const float cy = y + (i * kPileY + (noise(700 + (int) card) - 0.5f) * 1.4f) * spread;
        const int paper = 92 + (int) (34 * noise(800 + (int) card));
        cardShape(cx + 0.5f * spread, cy + 0.6f * spread, width, height, turn, SCREEN_COLOR(255, paper, paper - 5, paper - 16)); //the edge of the cardboard
        if (i > 1) cardShape(cx, cy, width, height, turn, SCREEN_COLOR(255, 14, 12, 11));
        else renderBack(cx, cy, height, turn, 1);
    }
}

float BoosterOpening::flown(size_t i) const
{
    return clamp01((mClock - mLeft[i]) / (mPulls[i].toBinder ? kBinderFlyTime : kFlyTime));
}

//The binder opens for the first new card, waits for the others, and closes when the pack is empty
float BoosterOpening::binderOpen() const
{
    float open = 0;
    for (size_t i = 0; i < mLeft.size() && !open; ++i)
        if (mPulls[i].toBinder) open = clamp01((mClock - mLeft[i]) / kOpenTime);
    if (mStage == SETTLE)
        open *= 1 - clamp01((mStageTime - (mPulls.back().toBinder ? kBinderFlyTime + 0.15f : 0.2f)) / 0.3f);
    return open * open * (3 - 2 * open);
}

//The binder of the set, next to the pack: every card the player did not have goes into one of its pockets
void BoosterOpening::renderBinder()
{
    if (mBinders.empty()) return;
    JRenderer * r = JRenderer::GetInstance();

    //which set: the one of the card in the middle if it is new, or of the last one that was
    int set = -1, count = 0;
    for (size_t i = 0; i < mPulls.size(); ++i)
        if (mPulls[i].toBinder && (set < 0 || i < mLeft.size() || (i == mCurrent && mStage == REVEAL))) set = mPulls[i].card->setId;
    std::map<int, BinderView>::const_iterator found = mBinders.find(set);
    if (found == mBinders.end()) return;
    const BinderView& binder = found->second;
    JQuadPtr sheet = WResourceManager::Instance()->RetrieveTempQuad(binder.sheet);

    const float enter = mStage == REVEAL && mCurrent == 0 ? 1 - easeOut(mStageTime / 0.4f) : 0;
    const float left = kBinderX + 110 * enter, top = kBinderY;
    const float open = binderOpen();

    r->FillRect(left + 3, top + 4, kBinderWidth, kBinderHeight, SCREEN_COLOR(110, 0, 0, 0));
    const PIXEL_TYPE leather = SCREEN_COLOR(255, binder.dye[0] * 7 / 10, binder.dye[1] * 7 / 10, binder.dye[2] * 7 / 10);
    if (sheet.get()) drawPiece(sheet->mTex, 126, 0, 88, 124, left, top, kBinderWidth, kBinderHeight, leather);
    else r->FillRect(left, top, kBinderWidth, kBinderHeight, leather);

    if (open > 0)
    {
        //the page with its nine pockets, and what this pack put into them
        r->FillRect(left + 2, top + 2, kBinderWidth - 5, kBinderHeight - 4, SCREEN_COLOR(255, 30, 28, 30));
        for (int i = 0; i < 9; ++i)
        {
            const float px = left + 15 + (i % 3) * kPocketStepX, py = top + 19.5f + (i / 3) * kPocketStepY;
            r->FillRect(px - 10.2f, py - kPocketCard / 2 - 0.5f, 20.4f, kPocketCard + 1, SCREEN_COLOR(255, 52, 50, 54));
        }
    }
    int landed = 0;
    float since = 10;
    for (size_t i = 0; i < mLeft.size(); ++i)
    {
        if (!mPulls[i].toBinder) continue;
        const int place = count++;
        if (flown(i) < 1) continue;
        if (mPulls[i].card->setId == set)
        {
            ++landed;
            since = mClock - mLeft[i] - kBinderFlyTime;
        }
        if (open <= 0 || place / 9 != mPageShown) continue;
        JQuadPtr quad = WResourceManager::Instance()->RetrieveCard(mPulls[i].card, RETRIEVE_THUMB);
        if (!quad.get()) quad = CardGui::AlternateThumbQuad(mPulls[i].card);
        if (!quad.get()) continue;
        const float px = left + 15 + (place % 3) * kPocketStepX, py = top + 19.5f + (place % 9 / 3) * kPocketStepY;
        quad->SetHotSpot(quad->mWidth / 2, quad->mHeight / 2);
        quad->SetColor(SCREEN_COLOR(255, 255, 255, 255));
        r->RenderQuad(quad.get(), px, py, 0, kPocketCard / quad->mHeight, kPocketCard / quad->mHeight);
        //the plastic of the pocket shines as the card slips in
        const float shine = 1 - (mClock - mLeft[i] - kBinderFlyTime) / 0.45f;
        if (shine > 0) r->FillRect(px - 10.2f, py - kPocketCard / 2, 20.4f, kPocketCard, SCREEN_COLOR((int) (150 * shine), 255, 240, 200));
    }

    //the cover turns around the back of the binder, on the left
    const float angle = open * 1.95f, far = kBinderWidth * cosf(angle), rise = 7 * sinf(angle);
    const float light = 0.62f + 0.38f * fabsf(cosf(angle));
    if (sheet.get())
    {
        const float dim = far < 0 ? light * 1.0f : light * 1.12f;
        const PIXEL_TYPE color = SCREEN_COLOR(255, std::min(255, (int) (binder.dye[0] * dim)), std::min(255, (int) (binder.dye[1] * dim)), std::min(255, (int) (binder.dye[2] * dim)));
        const float xs[4] = { left, left + far, left + far, left }, ys[4] = { top, top - rise, top + kBinderHeight + rise, top + kBinderHeight };
        const PIXEL_TYPE colors[4] = { color, color, color, color };
        drawPiece(sheet->mTex, 126, 0, 88, 124, xs, ys, colors);
    }
    if (far > 4)
    {
        //the symbol of the set, pressed into the leather and gilded
        JQuadPtr symbols = binder.symbol < 0 ? JQuadPtr() : WResourceManager::Instance()->RetrieveTempQuad("binder_symbols.png");
        const float middle = left + far * 0.54f, y = top + kBinderHeight * 0.42f, size = 1.9f;
        if (symbols.get())
        {
            JQuad stamp(symbols->mTex, (float) (binder.symbol % 28 * 18), (float) (binder.symbol / 28 * 18), 18, 18);
            stamp.SetHotSpot(9, 9);
            stamp.SetColor(SCREEN_COLOR(170, 0, 0, 0));
            r->RenderQuad(&stamp, middle - 1, y - 1, 0, size * far / kBinderWidth, size);
            stamp.SetColor(SCREEN_COLOR(255, binder.ink[0], binder.ink[1], binder.ink[2]));
            r->RenderQuad(&stamp, middle, y, 0, size * far / kBinderWidth, size);
        }
    }

    //how much of the set there is: what the player had in dull gold, what this pack added in bright gold
    WFont * font = WResourceManager::Instance()->GetWFont(Fonts::MAIN_FONT);
    const float middle = kSideX + 110 * enter, under = top + kBinderHeight + 5;
    font->SetScale(1);
    font->SetScale(std::min(1.0f, 100 / (font->GetStringWidth(binder.name.c_str()) + 1)));
    font->SetColor(SCREEN_COLOR(255, 196, 186, 164));
    font->DrawString(binder.name, middle, under, JGETEXT_CENTER);
    const float pop = since < 0.3f ? 1 - since / 0.3f : 0;
    std::ostringstream text;
    text << binder.have + landed << " / " << binder.total;
    font->SetScale(1 + 0.22f * pop);
    font->SetColor(SCREEN_COLOR(255, 242, 208 + (int) (40 * pop), 122 + (int) (110 * pop)));
    font->DrawString(text.str(), middle, under + 15 - 2 * pop, JGETEXT_CENTER);
    font->SetScale(1);
    const float width = 88, from = middle - width / 2, line = under + 33;
    r->FillRect(from - 1, line - 1, width + 2, 6, SCREEN_COLOR(255, 58, 50, 38));
    if (binder.total > 0)
    {
        const float had = width * std::min(binder.have, binder.total) / binder.total;
        const float now = width * std::min(binder.have + landed, binder.total) / binder.total;
        r->FillRect(from, line, had, 4, SCREEN_COLOR(255, 158, 126, 62));
        r->FillRect(from + had, line, std::max(landed ? 1.5f : 0.0f, now - had), 4, SCREEN_COLOR(255, 255, 226, 140));
        if (pop > 0)
        {
            additiveBlend(true);
            renderGlow(from + now, line + 2, 34 * pop + 8, 22 * pop + 6, fade(255, 214, 120, 0.9f * pop));
            additiveBlend(false);
        }
    }

    //what the pack brought, once the binder is closed
    if (mStage == SETTLE && open < 0.02f && count)
    {
        std::ostringstream news;
        news << "+" << count;
        const float t = clamp01((mStageTime - (kBinderFlyTime + 0.35f)) / 0.2f);
        font->SetScale(1.7f + 0.9f * (1 - t));
        font->SetColor(SCREEN_COLOR((int) (255 * t), 255, 226, 140));
        font->DrawString(news.str(), left + kBinderWidth * 0.54f, top + kBinderHeight * 0.66f, JGETEXT_CENTER);
        font->SetScale(1);
    }
}

//The cards that just left the middle: into the binder, or to the ones the player already had
void BoosterOpening::renderFlights()
{
    int place = 0;
    for (size_t i = 0; i < mLeft.size(); ++i)
    {
        const bool toBinder = mPulls[i].toBinder;
        const int pocket = toBinder ? place++ : 0;
        const float t = flown(i);
        if (t >= 1 || !toBinder) continue;
        JQuadPtr quad = WResourceManager::Instance()->RetrieveCard(mPulls[i].card, RETRIEVE_NORMAL, inkOf(i));
        if (t > 0.55f || !quad.get()) quad = WResourceManager::Instance()->RetrieveCard(mPulls[i].card, RETRIEVE_THUMB);
        if (!quad.get()) quad = CardGui::AlternateThumbQuad(mPulls[i].card);
        if (!quad.get()) continue;
        const float px = kBinderX + 15 + (pocket % 3) * kPocketStepX, py = kBinderY + 19.5f + (pocket % 9 / 3) * kPocketStepY;
        const float go = t * t * (3 - 2 * t), arc = sinf(t * (float) M_PI), full = 250 * kCardZoom;
        const float x = kCenterX + (px - kCenterX) * go, y = kCenterY + (py - kCenterY) * go - 20 * arc;
        const float height = full + (kPocketCard - full) * easeOut(t * 1.05f);
        cardShape(x + 5 * arc, y + 8 * arc, height * quad->mWidth / quad->mHeight, height, 0.1f * arc, SCREEN_COLOR((int) (110 * arc), 0, 0, 0));
        quad->SetHotSpot(quad->mWidth / 2, quad->mHeight / 2);
        quad->SetColor(SCREEN_COLOR(255, 255, 255, 255));
        JRenderer::GetInstance()->RenderQuad(quad.get(), x, y, 0.1f * arc, height / quad->mHeight, height / quad->mHeight);
    }
}

//On the left, the cards of the pack that already had their place in the binder
void BoosterOpening::renderKept()
{
    size_t all = 0;
    for (size_t i = 0; i < mPulls.size(); ++i)
        if (!mPulls[i].toBinder) ++all;
    if (!all) return;
    const float kAreaWidth = 136, kAreaHeight = 208, kAreaLeft = 8, kAreaTop = 28;
    int columns = 4;
    while (ceilf(all / (float) columns) * (kAreaWidth / columns) * 1.36f > kAreaHeight)
        ++columns;
    const float cellWidth = kAreaWidth / columns, cellHeight = cellWidth * 1.36f;

    size_t place = 0;
    for (size_t i = 0; i < mLeft.size(); ++i)
    {
        if (mPulls[i].toBinder) continue;
        MTGCard * card = mPulls[i].card;
        float x = kAreaLeft + (place % columns + 0.5f) * cellWidth, y = kAreaTop + (place / columns + 0.5f) * cellHeight, height = cellHeight - 3;
        if (!place++)
        {
            WFont * font = WResourceManager::Instance()->GetWFont(Fonts::MAIN_FONT);
            font->SetColor(SCREEN_COLOR((int) (255 * flown(i)), 196, 186, 164));
            font->DrawString(_("Already in your binders"), kAreaLeft + 2, 11);
        }
        JQuadPtr quad = WResourceManager::Instance()->RetrieveCard(card, RETRIEVE_THUMB);
        if (!quad.get()) quad = CardGui::AlternateThumbQuad(card);
        if (!quad.get()) continue;
        const float t = easeOut(flown(i)), full = 250 * kCardZoom;
        x = kCenterX + (x - kCenterX) * t;
        y = kCenterY + (y - kCenterY) * t;
        height = full + (height - full) * t;
        if (isSpecial(card))
        {
            additiveBlend(true);
            renderGlow(x, y, height * 1.25f, height * 1.6f, rarityColor(card, 0.8f * t));
            additiveBlend(false);
        }
        quad->SetHotSpot(quad->mWidth / 2, quad->mHeight / 2);
        quad->SetColor(SCREEN_COLOR(255, 255, 255, 255));
        JRenderer::GetInstance()->RenderQuad(quad.get(), x, y, 0, height / quad->mHeight, height / quad->mHeight);
    }
}

void BoosterOpening::renderCurrentCard()
{
    JRenderer * r = JRenderer::GetInstance();
    const Pull& pull = mPulls[mCurrent];
    MTGCard * card = pull.card;
    const bool special = isSpecial(card);
    const float flip = clamp01((mStageTime - flipDelay()) / flipTime());
    const bool faceUp = flip >= 0.5f;

    //The next card rises to the middle from the stack
    const float enter = easeOut(mStageTime / 0.2f);
    float x = kCenterX + (mCurrent > 0 ? (1 - enter) * 120 : 0);
    float y = kCenterY;
    if (!mClassic) pilePlace(mPulls.size() - 1 - mCurrent, x, y);

    if (isParty())
        renderParty(x, y, false);
    additiveBlend(true);
    if (special && !isParty())
    {
        float build = clamp01(mStageTime / flipDelay());
        float pulse = 0.85f + 0.15f * sinf(mClock * 6);
        if (mClassic && faceUp)
            renderRays(x, y, 330, mClock * 0.35f, rarityColor(card, 0.13f));
        renderGlow(x, y, 330 * pulse * build, 400 * pulse * build, rarityColor(card, (mClassic ? .75f : .32f) * build));
        if (mClassic && !faceUp) //it can't wait to be turned over
            y += 1.5f * build * sinf(mClock * 60);
    }
    else if (card->getRarity() == Constants::RARITY_U)
        renderGlow(x, y, 290, 350, rarityColor(card, 0.35f * flip));
    additiveBlend(false);

    if (flip >= 1)
    {
        const float pop = isParty() ? 0.07f * expf(-7 * (mStageTime - flipDelay() - flipTime())) : 0;
        Pos pos(x, y, kCardZoom * (1 + pop), 0, 255);
        CardGui::DrawCard(card, pos, DrawMode::kNormal, false, false, false, pull.foil);
    }
    else
    {
        //Turn the card around its vertical axis
        JQuadPtr quad = faceUp ? WResourceManager::Instance()->RetrieveCard(card, RETRIEVE_NORMAL, inkOf(mCurrent)) : WResourceManager::Instance()->GetQuad(kGenericCardID);
        if (!quad.get())
            quad = WResourceManager::Instance()->GetQuad(kGenericCardID);
        if (quad.get())
        {
            float lift = 1 + 0.06f * sinf(flip * (float) M_PI);
            if (!mClassic)
            {
                //the card is picked up, turned in the air and put down again: it throws a shadow on the pile
                const float air = sinf(flip * (float) M_PI);
                lift = 1 + 0.09f * air;
                const float width = 250 * kCardZoom * quad->mWidth / quad->mHeight;
                if (air > 0.02f) cardShape(x + 9 * air, y + 11 * air, width * (0.25f + 0.75f * fabsf(cosf(flip * (float) M_PI))), 250 * kCardZoom, 0, SCREEN_COLOR((int) (120 * air), 0, 0, 0));
                y -= 5 * air;
                if (!faceUp)
                {
                    renderBack(x, y, 250 * kCardZoom * lift, 0, fabsf(cosf(flip * (float) M_PI)));
                    return;
                }
            }
            float scale = kCardZoom * lift * 250 / quad->mHeight;
            quad->SetColor(SCREEN_COLOR(255, 255, 255, 255));
            const float turned = scale * fabsf(cosf(flip * (float) M_PI));
            r->RenderQuad(quad.get(), x, y, 0, turned, scale);
            if (faceUp && inkOf(mCurrent) == TEXTURE_SUB_FOIL)
                CardGui::DrawFoil(quad.get(), x, y, 0, turned, scale);
        }
    }
    if (isParty())
        renderParty(x, y, true);

    if (!isFaceUp())
        return;

    if (!mClassic)
    {
        //above the binder: how rare it is, and whether it is new
        WFont * font = WResourceManager::Instance()->GetWFont(Fonts::MAIN_FONT);
        font->SetColor(rarityColor(card, 1));
        font->DrawString(rarityName(card), kSideX, 9, JGETEXT_CENTER);
        const string tag = pull.foil ? _("Foil unlocked") : pull.isNew ? _("New") : pull.toBinder ? _("New printing") : "";
        if (tag.size())
        {
            const float pop = 1 + 0.3f * (1 - easeOut((mStageTime - flipDelay() - flipTime()) / 0.25f));
            const float width = (font->GetStringWidth(tag.c_str()) + 14) * pop, height = 15 * pop;
            r->FillRect(kSideX - width / 2, 34 - height / 2, width, height, SCREEN_COLOR(215, 26, 19, 8));
            r->DrawRect(kSideX - width / 2, 34 - height / 2, width, height, SCREEN_COLOR(255, 205, 160, 70));
            font->SetColor(isParty() ? rainbow(mClock * 0.5f, 1) : SCREEN_COLOR(255, 242, 208, 122));
            font->DrawString(tag, kSideX, 28, JGETEXT_CENTER);
        }
        if (mCurrent + 1 < mPulls.size())
        {
            std::ostringstream text;
            text << mPulls.size() - 1 - mCurrent << " " << _("left");
            font->SetColor(SCREEN_COLOR(255, 196, 186, 164));
            font->DrawString(text.str(), kSideX, 222, JGETEXT_CENTER);
        }
        return;
    }
    const float labelX = SCREEN_WIDTH_F - 56;
    WFont * font = WResourceManager::Instance()->GetWFont(Fonts::MAIN_FONT);
    font->SetColor(rarityColor(card, 1));
    font->DrawString(rarityName(card), labelX, 30, JGETEXT_CENTER);
    if (pull.isNew)
    {
        //A small gold tag, in the colors of the menus
        float pop = 1 + 0.3f * (1 - easeOut((mStageTime - flipDelay() - flipTime()) / 0.25f));
        float width = 34 * pop, height = 14 * pop;
        float left = labelX - width / 2, top = 53 - height / 2;
        r->FillRect(left, top, width, height, SCREEN_COLOR(215, 26, 19, 8));
        r->DrawRect(left, top, width, height, SCREEN_COLOR(255, 205, 160, 70));
        font->SetColor(SCREEN_COLOR(255, 242, 208, 122));
        font->DrawString(_("New"), labelX, 47, JGETEXT_CENTER);
    }
    if (pull.foil)
    {
        r->FillRect(labelX - 49, 69, 98, 16, SCREEN_COLOR(215, 26, 19, 8));
        font->SetColor(SCREEN_COLOR(255, 242, 208, 122));
        font->DrawString(_("Foil unlocked"), labelX, 70, JGETEXT_CENTER);
    }
}

//Around a foil. Behind it: lights of all colours that circle its back, faster and brighter, then rays as it turns. In front of it: one
//reflection that runs over the card
void BoosterOpening::renderParty(float x, float y, bool front)
{
    const float before = clamp01(mStageTime / (flipDelay() + flipTime() / 2));
    const float after = std::max(0.0f, mStageTime - flipDelay() - flipTime() / 2);
    additiveBlend(true);
    if (!front)
    {
        const float calm = clamp01((after - 0.9f) / (kPartyTime - 0.9f)); //a little of it stays
        const float light = before * (1 - 0.72f * calm);
        const float turn = mStageTime * 1.2f + 4 * before * before * before;
        if (after > 0 && calm < 1)
            for (int i = 0; i < 2; ++i)
                renderRays(x, y, 330, mClock * (i ? -0.45f : 0.6f), rainbow(mClock * 0.4f + i * 0.5f, 0.20f * clamp01(after * 6) * (1 - calm)));
        const int kLights = 6;
        for (int i = 0; i < kLights; ++i)
        {
            const float angle = turn + i * 2 * (float) M_PI / kLights;
            const float size = 190 + 90 * before;
            renderGlow(x + 72 * cosf(angle), y + 104 * sinf(angle), size, size, rainbow(i / (float) kLights + mClock * 0.15f, 0.95f * light));
        }
    }
    else if (after > flipTime() / 2 && after < 1.1f)
    {
        const float height = 250 * kCardZoom - 6, width = height * 0.7f - 4;
        const float left = x - width / 2, top = y - height / 2, t = (after - flipTime() / 2) / (1.1f - flipTime() / 2);
        const float at = -110 + (width + 200) * t * (2 - t), slant = 62;
        static const float shift[3] = { 0, 14, 40 }, wide[3] = { 14, 26, 14 };
        for (int band = 0; band < 3; ++band)
        {
            const PIXEL_TYPE color = band == 1 ? fade(255, 255, 255, 0.55f * (1 - t)) : rainbow(band ? 0.62f : 0.05f, 0.45f * (1 - t));
            const float from = at + shift[band], to = from + wide[band];
            float xs[8] = { from + slant, to + slant, to, from }, ys[8] = { 0, 0, height, height };
            int count = 4;
            for (int side = 0; side < 2 && count; ++side) //only what is on the card
            {
                float cx[8], cy[8];
                int kept = 0;
                const float edge = side ? width : 0;
                for (int i = 0; i < count; ++i)
                {
                    const int n = (i + 1) % count;
                    const bool in = side ? xs[i] <= edge : xs[i] >= edge, nextIn = side ? xs[n] <= edge : xs[n] >= edge;
                    if (in)
                    {
                        cx[kept] = xs[i];
                        cy[kept++] = ys[i];
                    }
                    if (in != nextIn)
                    {
                        cx[kept] = edge;
                        cy[kept++] = ys[i] + (ys[n] - ys[i]) * (edge - xs[i]) / (xs[n] - xs[i]);
                    }
                }
                count = kept;
                std::copy(cx, cx + kept, xs);
                std::copy(cy, cy + kept, ys);
            }
            for (int i = 0; i < count; ++i)
            {
                xs[i] += left;
                ys[i] += top;
            }
            if (count > 2)
                JRenderer::GetInstance()->FillPolygon(xs, ys, count, color);
        }
    }
    additiveBlend(false);
}

void BoosterOpening::renderRevealedCards()
{
    //Choose the largest size that lets the whole pack fit on the left of the screen
    const float kAreaWidth = 136, kAreaHeight = 224, kAreaLeft = 8, kAreaTop = 12;
    int columns = 4;
    while (ceilf(mPulls.size() / (float) columns) * (kAreaWidth / columns) * 1.36f > kAreaHeight)
        ++columns;
    const float cellWidth = kAreaWidth / columns;
    const float cellHeight = cellWidth * 1.36f;

    for (size_t i = 0; i < mCurrent; ++i)
    {
        MTGCard * card = mPulls[i].card;
        JQuadPtr quad = WResourceManager::Instance()->RetrieveCard(card, RETRIEVE_THUMB);
        if (!quad.get())
            quad = CardGui::AlternateThumbQuad(card);
        if (!quad.get())
            continue;

        float x = kAreaLeft + (i % columns + 0.5f) * cellWidth;
        float y = kAreaTop + (i / columns + 0.5f) * cellHeight;
        float height = cellHeight - 3;
        if (i + 1 == mCurrent) //this one is still on its way
        {
            float t = easeOut(mStageTime / kFlyTime);
            x = kCenterX + (x - kCenterX) * t;
            y = kCenterY + (y - kCenterY) * t;
            height = 250 * kCardZoom + (height - 250 * kCardZoom) * t;
        }

        if (isSpecial(card))
        {
            additiveBlend(true);
            renderGlow(x, y, height * 1.25f, height * 1.6f, rarityColor(card, 0.8f));
            additiveBlend(false);
        }
        quad->SetHotSpot(quad->mWidth / 2, quad->mHeight / 2);
        quad->SetColor(SCREEN_COLOR(255, 255, 255, 255));
        JRenderer::GetInstance()->RenderQuad(quad.get(), x, y, 0, height / quad->mHeight, height / quad->mHeight);
    }
}

void BoosterOpening::renderSparks()
{
    if (mSparks.empty())
        return;
    additiveBlend(true);
    for (size_t i = 0; i < mSparks.size(); ++i)
    {
        const Spark& s = mSparks[i];
        float size = 12 * (1 - s.age / s.life) + 2;
        renderGlow(s.x, s.y, size, size, s.color);
    }
    additiveBlend(false);
}

void BoosterOpening::renderHelp()
{
    const float y = SCREEN_HEIGHT_F - 16;
    switch (mStage)
    {
    case SEALED:
        if (!mClassic && mStageTime > kPackEnterTime && !mPicture.empty() && mTear == 0 && mGrip == 0)
        {
            WFont * font = WResourceManager::Instance()->GetWFont(Fonts::MAIN_FONT);
            font->SetScale(.85f);
            font->SetColor(SCREEN_COLOR(255,232,219,187));
            font->DrawString(_("Stick to tilt").c_str(), 50, y, JGETEXT_LEFT);
            font->SetScale(1);
            font->SetColor(SCREEN_COLOR(255,255,255,255));
        }
        if (mStageTime > kPackEnterTime)
            SimpleMenu::RenderButtonHint(JGE_BTN_SEC, _("Skip"), SimpleMenu::RenderButtonHint(JGE_BTN_OK, _("Hold to open"), 160, y), y);
        break;
    case REVEAL:
        if (isFaceUp())
            SimpleMenu::RenderButtonHint(JGE_BTN_SEC, _("Skip"), SimpleMenu::RenderButtonHint(JGE_BTN_OK, mCurrent + 1 < mPulls.size() ? _("Next") : _("Done"), 190, y), y);
        break;
    default:
        break;
    }
}
