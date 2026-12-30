#ifndef _SURPRISES_H_
#define _SURPRISES_H_

#include <math.h>
#include <string>
#include <JGE.h>
#include <JRenderer.h>
#include "MTGDefinitions.h"
#include "Translate.h"
#include "WFont.h"
#include "WResourceManager.h"

/* Small things to be found by the player. Nothing here changes the game, and nothing here is announced anywhere. */

class Lost //someone small who is looking for the way
{
    float mTime, mY;
    bool mGoing;

    static void disc(float x, float y, float radius, PIXEL_TYPE color) { JRenderer::GetInstance()->FillPolygon(x, y, radius * 2, 18, 0, color); }

    static void limb(float x0, float y0, float x1, float y1, float w, PIXEL_TYPE color)
    {
        const float dx = x1 - x0, dy = y1 - y0, l = sqrtf(dx * dx + dy * dy) + 0.01f, nx = -dy / l * w / 2, ny = dx / l * w / 2;
        float xs[4] = { x0 + nx, x1 + nx, x1 - nx, x0 - nx }, ys[4] = { y0 + ny, y1 + ny, y1 - ny, y0 - ny };
        JRenderer::GetInstance()->FillPolygon(xs, ys, 4, color);
    }

    static float part(float t, float from, float to) { return t <= from ? 0 : (t >= to ? 1 : (t - from) / (to - from)); }

public:
    Lost() : mTime(0), mY(0), mGoing(false) {}
    bool going() const { return mGoing; }
    void stop() { mGoing = false; }
    void start(float y)
    {
        if (mGoing) return;
        mGoing = true;
        mTime = 0;
        mY = y;
    }
    void update(float dt)
    {
        if (!mGoing) return;
        mTime += dt > 0.05f ? 0.05f : dt;
        if (mTime > 14.6f) mGoing = false;
    }
    void render() const
    {
        if (!mGoing) return;
        JRenderer * r = JRenderer::GetInstance();
        const float t = mTime;
        //in from the left, stops, looks around, goes back a little, stops, remembers, hurries off
        const float x = -20 + 190 * part(t, 0, 4) - 62 * part(t, 6.6f, 8.2f) + 405 * part(t, 10.4f, 14.5f);
        const bool walks = t < 4 || (t > 6.6f && t < 8.2f) || t > 10.4f;
        const float side = t > 6.6f && t < 9.2f ? -1.f : 1.f, pace = t * (t > 10.4f ? 17 : 10);
        const float hop = walks ? 1.6f * fabsf(sinf(pace)) : 0.4f * sinf(t * 3), y = mY - hop;
        float look = side * 1.8f, up = 0;
        if (t > 4 && t < 6.6f)
        {
            look = 2.6f * sinf((t - 4) * 3.4f);
            up = -1;
        }
        else if (t > 8.2f && t < 9.2f) up = -2;
        const bool blinks = fmodf(t, 2.3f) < 0.11f;

        const PIXEL_TYPE skin = SCREEN_COLOR(255, 158, 178, 172), shade = SCREEN_COLOR(255, 112, 132, 130), coat = SCREEN_COLOR(255, 104, 74, 48), ink = SCREEN_COLOR(255, 26, 24, 30);
        float sx[8], sy[8];
        for (int i = 0; i < 8; ++i)
        {
            sx[i] = x + 9 * cosf(i * 0.7854f);
            sy[i] = mY + 13.5f + 2.2f * sinf(i * 0.7854f);
        }
        r->FillPolygon(sx, sy, 8, SCREEN_COLOR(100, 0, 0, 0));

        const float step = walks ? 3.6f * sinf(pace) : 0;
        limb(x - 2.4f, y + 7, x - 2.4f + step, mY + 13, 2.2f, shade);
        limb(x + 2.4f, y + 7, x + 2.4f - step, mY + 13, 2.2f, skin);
        float cx[4] = { x - 3.6f, x + 3.6f, x + 6, x - 6 }, cy[4] = { y - 1, y - 1, y + 9, y + 9 };
        r->FillPolygon(cx, cy, 4, coat);
        const float arm = t > 4 && t < 6.6f ? -4.f : 5.f;
        limb(x - 4.5f, y + 2, x - 8 - 0.5f * step, y + 2 + arm, 1.8f, shade);
        limb(x + 4.5f, y + 2, x + 8 - 0.5f * step, y + 2 + arm, 1.8f, skin);

        disc(x, y - 7, 9.4f, ink);
        disc(x, y - 7, 8.6f, skin);
        limb(x - 8, y - 11, x - 11.5f, y - 14, 2.6f, skin);
        limb(x + 8, y - 11, x + 11.5f, y - 14, 2.6f, skin);
        disc(x + look * 0.4f, y - 7.5f, 6.2f, blinks ? shade : SCREEN_COLOR(255, 246, 242, 226));
        if (blinks) limb(x + look * 0.4f - 5, y - 7.5f, x + look * 0.4f + 5, y - 7.5f, 1.2f, ink);
        else
        {
            disc(x + look, y - 7.5f + up, 3.4f, SCREEN_COLOR(255, 176, 122, 44));
            disc(x + look, y - 7.5f + up, 1.9f, ink);
            disc(x + look - 1.1f, y - 8.8f + up, 0.8f, SCREEN_COLOR(255, 255, 255, 255));
        }

        const char * thought = t > 4.3f && t < 6.4f ? "?" : (t > 9.3f && t < 10.4f ? "!" : NULL);
        if (thought)
        {
            WFont * font = WResourceManager::Instance()->GetWFont(Fonts::MAIN_FONT);
            font->SetScale(1.5f);
            font->SetColor(SCREEN_COLOR(255, 255, 232, 160));
            font->DrawString(thought, x, y - 39 + 1.5f * sinf(t * 6), JGETEXT_CENTER);
            font->SetScale(DEFAULT_MAIN_FONT_SCALE);
            font->SetColor(SCREEN_COLOR(255, 255, 255, 255));
        }
    }
};

class Flock //the most feared of all creatures
{
    float mTime;

public:
    Flock() : mTime(100) {}
    void start() { if (mTime > 4.4f) mTime = 0; }
    void update(float dt) { if (mTime < 100) mTime += dt > 0.05f ? 0.05f : dt; }
    void render() const
    {
        if (mTime > 4.4f) return;
        JRenderer * r = JRenderer::GetInstance();
        const float dark = mTime < 0.5f ? mTime / 0.5f : (mTime > 3.6f ? (4.4f - mTime) / 0.8f : 1);
        r->FillRect(0, 0, SCREEN_WIDTH_F, SCREEN_HEIGHT_F, SCREEN_COLOR((int) (95 * dark), 8, 10, 34));
        const float flash = mTime > 1.3f && mTime < 1.6f ? 1 - (mTime - 1.3f) / 0.3f : 0;
        if (flash > 0) r->FillRect(0, 0, SCREEN_WIDTH_F, SCREEN_HEIGHT_F, SCREEN_COLOR((int) (130 * flash), 214, 226, 255));
        for (int i = 0; i < 34; ++i)
        {
            const float a = fmodf(fabsf(sinf(i * 7.31f) * 917.3f), 1), b = fmodf(fabsf(sinf(i * 3.77f) * 533.9f), 1);
            const float size = 6 + 15 * a * a, t = mTime - b * 1.5f;
            if (t < 0) continue;
            const float x = SCREEN_WIDTH_F + 30 - t * (190 + 130 * a), y = 14 + 215 * fmodf(i * 0.381966f, 1) + 9 * sinf(t * 3 + i) - 14 * t;
            if (x < -30) continue;
            const float beat = sinf(mTime * (15 - 5 * a) + i * 1.7f), tip = -size * (0.15f + 0.75f * beat);
            const PIXEL_TYPE color = SCREEN_COLOR(255, 14, 14, 24);
            float body[5][2] = { { -0.95f, -0.02f }, { -0.45f, -0.2f }, { 0.75f, -0.05f }, { 1.05f, 0.16f }, { -0.3f, 0.2f } };
            float xs[5], ys[5];
            for (int j = 0; j < 5; ++j)
            {
                xs[j] = x + body[j][0] * size;
                ys[j] = y + body[j][1] * size;
            }
            r->FillPolygon(xs, ys, 5, color);
            for (int wing = 0; wing < 2; ++wing)
            {
                const float reach = wing ? 0.75f : 1;
                float wx[4] = { x - 0.3f * size, x + 0.12f * size, x + 0.95f * size * reach, x + 0.42f * size }, wy[4] = { y, y + tip * reach * 0.8f, y + tip * 1.25f * reach, y };
                r->FillPolygon(wx, wy, 4, wing ? color : SCREEN_COLOR(255, 34, 34, 54));
            }
        }
    }
};

class Grumble //a merchant has a patience too
{
    int mAsked, mLine;
    float mSince, mShown;

public:
    Grumble() : mAsked(0), mLine(-1), mSince(100), mShown(100) {}
    void reset() { mAsked = 0; mShown = 100; }
    void asked()
    {
        mAsked = mSince < 1.6f ? mAsked + 1 : 1;
        mSince = 0;
        if (mAsked < 8) return;
        mAsked = 0;
        mShown = 0;
        mLine = (mLine + 1) % 5;
    }
    void update(float dt)
    {
        if (mSince < 100) mSince += dt;
        if (mShown < 100) mShown += dt;
    }
    void render() const
    {
        static const char * const lines[5] = { "This is a shop,\nnot a library!", "You touch it,\nyou buy it.", "The rat is\nnot for sale.", "Black Lotus?\nSold it yesterday.", "I was a 1/1 once.\nThen I grew up." };
        if (mShown > 3.6f || mLine < 0) return;
        JRenderer * r = JRenderer::GetInstance();
        const float in = mShown < 0.18f ? mShown / 0.18f : 1, out = mShown > 3.2f ? (3.6f - mShown) / 0.4f : 1;
        const int alpha = (int) (255 * out);
        const float pop = in * (1 + 0.12f * sinf(in * (float) M_PI));
        const float w = 146 * pop, h = 48 * pop, x = 246 - w / 2, y = 34 - h / 2;
        const PIXEL_TYPE paper = SCREEN_COLOR(alpha * 235 / 255, 20, 14, 10), edge = SCREEN_COLOR(alpha, 205, 160, 70);
        float tx[3] = { x + 6, x + 24, x - 18 }, ty[3] = { y + h - 12, y + h, y + h + 16 };
        r->FillRect(x, y, w, h, paper);
        r->DrawRect(x, y, w, h, edge);
        r->FillPolygon(tx, ty, 3, edge);
        if (in < 1) return;
        const std::string all = _(lines[mLine]);
        const size_t cut = all.find('\n');
        WFont * font = WResourceManager::Instance()->GetWFont(Fonts::MAIN_FONT);
        font->SetScale(1);
        font->SetColor(SCREEN_COLOR(alpha, 255, 236, 190));
        font->DrawString(all.substr(0, cut).c_str(), 246, 18, JGETEXT_CENTER);
        if (cut != std::string::npos) font->DrawString(all.substr(cut + 1).c_str(), 246, 35, JGETEXT_CENTER);
        font->SetColor(SCREEN_COLOR(255, 255, 255, 255));
    }
};

#endif
