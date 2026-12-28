#include "PrecompiledHeader.h"

#include "CardBurn.h"
#include "GameOptions.h"
#include "MTGCard.h"
#include "MTGDeck.h"
#include "WResourceManager.h"

namespace
{
    const float kBurnTime = 1.0f; //from the first flame to the last piece of the card
    const float kHeat = 0.2f; //for how long a point darkens before the fire reaches it
    const float kChar = 0.075f; //and for how long it is black
    const float kLift = 44; //how far the card rises while it burns
    const float kGone = 0.045f; //how long it takes the burnt edge to fall away
    const size_t kMaxEmbers = 40;

    float unit()
    {
        return rand() / (float) RAND_MAX;
    }

    int mix(int from, int to, float k)
    {
        return (int) (from + (to - from) * k);
    }
}

//Where the card is now, and how large: it rises, quickly at first, and grows a little, as a thing that comes nearer
void CardBurn::place(float& left, float& top, float& width, float& height) const
{
    float k = 1 - mTime / 0.55f;
    k = k > 0 ? 1 - k * k * k : 1;
    width = 200 * mScale * (1 + 0.06f * k);
    height = 285 * mScale * (1 + 0.06f * k);
    left = mX - width / 2;
    top = mY - height / 2 - kLift * k;
}

CardBurn::CardBurn() :
    mCard(NULL), mX(0), mY(0), mScale(1), mTime(0)
{
}

void CardBurn::start(MTGCard * card, float x, float y, float scale)
{
    mCard = card;
    mX = x;
    mY = y;
    mScale = scale;
    mTime = 0;
    mEmbers.clear();

    //The fire starts at two points and spreads from them, faster here and slower there: a coarse grid of chances,
    //read smoothly, makes the edge of the holes ragged
    const float fx[2] = { unit(), unit() }, fy[2] = { 0.55f + 0.45f * unit(), unit() };
    float coarse[7][6];
    for (int i = 0; i < 7; ++i)
        for (int j = 0; j < 6; ++j)
            coarse[i][j] = unit();

    float least = 1e9f, most = -1e9f;
    for (int row = 0; row <= kRows; ++row)
        for (int col = 0; col <= kCols; ++col)
        {
            const float u = col / (float) kCols, v = row / (float) kRows;
            float distance = 1e9f;
            for (int k = 0; k < 2; ++k)
            {
                const float dx = (u - fx[k]) * 0.7f, dy = v - fy[k]; //a card is 0.7 times as wide as it is high
                distance = std::min(distance, sqrtf(dx * dx + dy * dy));
            }
            const float gu = u * 4.999f, gv = v * 5.999f; //the grid of chances is 6 by 7
            const int cu = (int) gu, cv = (int) gv;
            const float tu = gu - cu, tv = gv - cv;
            const float rough = (coarse[cv][cu] * (1 - tu) + coarse[cv][cu + 1] * tu) * (1 - tv) + (coarse[cv + 1][cu] * (1 - tu) + coarse[cv + 1][cu + 1] * tu) * tv;
            const float at = distance + 0.45f * rough + 0.06f * unit();
            mBurnAt[row * (kCols + 1) + col] = at;
            least = std::min(least, at);
            most = std::max(most, at);
        }
    for (int i = 0; i < (kRows + 1) * (kCols + 1); ++i)
        mBurnAt[i] = 0.06f + (kBurnTime - 0.06f) * (mBurnAt[i] - least) / (most - least);
}

void CardBurn::Update(float dt)
{
    if (!mCard)
        return;
    if (dt > 0.05f)
        dt = 0.05f;
    mTime += dt;

    for (size_t i = 0; i < mEmbers.size();)
    {
        Ember& e = mEmbers[i];
        e.age += dt;
        if (e.age >= e.life)
        {
            e = mEmbers.back();
            mEmbers.pop_back();
            continue;
        }
        e.vy -= 40 * dt; //hot air rises
        e.vx += (unit() - 0.5f) * 120 * dt;
        e.x += e.vx * dt;
        e.y += e.vy * dt;
        ++i;
    }

    //embers leave the places that are burning now
    float cardLeft, cardTop, width, height;
    place(cardLeft, cardTop, width, height);
    for (int tries = 0; tries < 24 && mEmbers.size() < kMaxEmbers; ++tries)
    {
        const int row = rand() % (kRows + 1), col = rand() % (kCols + 1);
        const float left = mBurnAt[row * (kCols + 1) + col] - mTime;
        if (left > 0.03f || left < -0.03f)
            continue;
        Ember e = { cardLeft + width * col / kCols, cardTop + height * row / kRows, (unit() - 0.5f) * 30, -20 - 50 * unit(), 0, 0.4f + 0.5f * unit() };
        mEmbers.push_back(e);
    }

    if (mTime > kBurnTime + kGone && mEmbers.empty())
        mCard = NULL;
}

//What the fire has made of a point of the card: untouched, darkened by the heat, charred, gone
PIXEL_TYPE CardBurn::colorAt(int point) const
{
    const float left = mBurnAt[point] - mTime;
    if (left >= kHeat)
        return SCREEN_COLOR(255, 255, 255, 255);
    if (left >= kChar)
    {
        const float k = (left - kChar) / (kHeat - kChar);
        return SCREEN_COLOR(255, mix(130, 255, k), mix(62, 255, k), mix(24, 255, k));
    }
    if (left >= 0)
    {
        const float k = left / kChar;
        return SCREEN_COLOR(255, mix(26, 130, k), mix(10, 62, k), mix(5, 24, k));
    }
    const float k = 1 + left / kGone;
    return SCREEN_COLOR(k > 0 ? (int) (255 * k) : 0, 26, 10, 5);
}

//The glow of the edge that is burning
PIXEL_TYPE CardBurn::glowAt(int point) const
{
    const float left = mBurnAt[point] - mTime;
    float glow = 1 - fabsf(left - 0.01f) / 0.045f;
    if (glow <= 0)
        return SCREEN_COLOR(0, 255, 110, 20);
    return SCREEN_COLOR((int) (215 * glow), 255, 100 + (int) (110 * glow), 16 + (int) (70 * glow * glow));
}

void CardBurn::Render()
{
    if (!mCard)
        return;
    JRenderer * r = JRenderer::GetInstance();
    JQuadPtr picture;
    if (!options[Options::DISABLECARDS].number)
        picture = WResourceManager::Instance()->RetrieveCard(mCard, RETRIEVE_EXISTING);
    if (!picture.get()) //a card that is shown as text burns as the back of a card
        picture = WResourceManager::Instance()->GetQuad(kGenericCardID);
    if (!picture.get())
    {
        mCard = NULL;
        return;
    }
    float tx, ty, tw, th;
    picture->GetTextureRect(&tx, &ty, &tw, &th);
    float left, top, width, height;
    place(left, top, width, height);
    const float cellW = width / kCols, cellH = height / kRows;

    if (mTime < kBurnTime + kGone)
    {
        //the card, piece by piece, each corner of a piece as the fire has left it
        JQuad piece(picture->mTex, tx, ty, tw / kCols, th / kRows);
        for (int row = 0; row < kRows; ++row)
            for (int col = 0; col < kCols; ++col)
            {
                const int at = row * (kCols + 1) + col;
                const int points[4] = { at + kCols + 1, at + kCols + 2, at + 1, at }; //bottom left, bottom right, top right, top left
                VertexColor corners[4];
                bool seen = false;
                for (int i = 0; i < 4; ++i)
                {
                    corners[i].color = colorAt(points[i]);
                    if (mBurnAt[points[i]] - mTime > -kGone)
                        seen = true;
                    corners[i].x = left + (col + (i == 1 || i == 2 ? 1 : 0)) * cellW;
                    corners[i].y = top + (row + (i < 2 ? 1 : 0)) * cellH;
                    corners[i].z = 0;
                }
                if (!seen)
                    continue;
                piece.SetTextureRect(tx + col * tw / kCols, ty + row * th / kRows, tw / kCols, th / kRows);
                r->RenderQuad(&piece, corners);
            }

        r->SetTexBlend(BLEND_SRC_ALPHA, BLEND_ONE);
        for (int row = 0; row < kRows; ++row)
            for (int col = 0; col < kCols; ++col)
            {
                const int at = row * (kCols + 1) + col;
                const float nearest = std::min(std::min(fabsf(mBurnAt[at] - mTime), fabsf(mBurnAt[at + 1] - mTime)),
                                               std::min(fabsf(mBurnAt[at + kCols + 1] - mTime), fabsf(mBurnAt[at + kCols + 2] - mTime)));
                if (nearest > 0.06f)
                    continue;
                PIXEL_TYPE colors[4] = { glowAt(at), glowAt(at + 1), glowAt(at + kCols + 1), glowAt(at + kCols + 2) };
                r->FillRect(left + col * cellW, top + row * cellH, cellW, cellH, colors);
            }
        r->SetTexBlend(BLEND_SRC_ALPHA, BLEND_ONE_MINUS_SRC_ALPHA);
    }

    if (mEmbers.empty())
        return;
    JQuadPtr spark = WResourceManager::Instance()->GetQuad("stars");
    if (!spark.get())
        return;
    r->SetTexBlend(BLEND_SRC_ALPHA, BLEND_ONE);
    for (size_t i = 0; i < mEmbers.size(); ++i)
    {
        const Ember& e = mEmbers[i];
        const float k = 1 - e.age / e.life, size = 3 + 7 * k;
        spark->SetColor(SCREEN_COLOR((int) (255 * k), 255, 90 + (int) (130 * k), 20 + (int) (60 * k)));
        r->RenderQuad(spark.get(), e.x, e.y, 0, size / spark->mWidth, size / spark->mHeight);
    }
    spark->SetColor(SCREEN_COLOR(255, 255, 255, 255));
    r->SetTexBlend(BLEND_SRC_ALPHA, BLEND_ONE_MINUS_SRC_ALPHA);
}
