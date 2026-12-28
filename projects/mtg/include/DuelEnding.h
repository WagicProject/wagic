#ifndef _DUEL_ENDING_H_
#define _DUEL_ENDING_H_

#include <math.h>
#include <JGE.h>
#include <JRenderer.h>
#include "GameOptions.h"
#include "WResourceManager.h"

/*
** The second in which a duel ends, drawn over the screen that tells who won. A planeswalker's spark: it bursts into light
** when the player wins, it flickers and goes out when the player loses. It never holds the buttons back.
*/
class DuelEnding
{
    bool mWon;
    float mAge;

    static float clamp01(float v) { return v < 0 ? 0 : (v > 1 ? 1 : v); }
    static float noise(int i) { return fmodf(fabsf(sinf(i * 12.9898f) * 4375.85f), 1.0f); }

    static void glow(float x, float y, float w, float h, int alpha, int r, int g, int b)
    {
        JQuadPtr lights = WResourceManager::Instance()->RetrieveTempQuad("particles.png");
        if (!lights.get() || alpha <= 0) return;
        JQuad light(lights->mTex, 0, 0, 32, 32);
        light.SetHotSpot(16, 16);
        light.SetColor(SCREEN_COLOR(alpha > 255 ? 255 : alpha, r, g, b));
        JRenderer::GetInstance()->RenderQuad(&light, x, y, 0, w / 32, h / 32);
    }

public:
    DuelEnding() : mWon(false), mAge(100) {}

    void start(bool won)
    {
        mWon = won;
        mAge = options[Options::DISABLEIMPACT].number ? 100.f : 0.f;
    }

    void update(float dt) { if (mAge < 100) mAge += dt > 0.05f ? 0.05f : dt; }

    void render() const
    {
        if (mAge > 2.0f) return;
        JRenderer * r = JRenderer::GetInstance();
        const float x = SCREEN_WIDTH_F / 2, y = 108;
        if (mWon)
        {
            //dark for a moment, then the light of the spark uncovers what is written
            const float dark = 1 - clamp01((mAge - 0.12f) / 0.4f);
            if (dark > 0) r->FillRect(0, 0, SCREEN_WIDTH_F, SCREEN_HEIGHT_F, SCREEN_COLOR((int) (255 * dark), 0, 0, 0));
            const float grow = 1 - powf(1 - clamp01(mAge / 0.7f), 3), fade = 1 - clamp01((mAge - 0.35f) / 1.05f);
            if (fade <= 0) return;
            r->SetTexBlend(BLEND_SRC_ALPHA, BLEND_ONE);
            const float length = 40 + 330 * grow;
            for (int i = 0; i < 14; ++i)
            {
                const float a = i * 0.4488f + mAge * 0.35f + 0.12f * sinf(i * 2.3f), half = 0.035f + 0.05f * noise(i);
                float xs[3] = { x, x + length * cosf(a - half), x + length * cosf(a + half) };
                float ys[3] = { y, y + length * sinf(a - half), y + length * sinf(a + half) };
                r->FillPolygon(xs, ys, 3, SCREEN_COLOR((int) (62 * fade), 255, 206, 110));
            }
            glow(x, y, 120 + 460 * grow, 120 + 360 * grow, (int) (235 * fade), 255, 190, 84);
            glow(x, y, 60 + 90 * grow, 60 + 90 * grow, (int) (255 * fade), 255, 246, 214);
            //the five colors of mana are thrown out of it, each with a tail
            static const int colors[5][3] = { { 255, 246, 206 }, { 84, 160, 255 }, { 176, 120, 226 }, { 255, 92, 58 }, { 84, 226, 120 } };
            for (int i = 0; i < 20; ++i)
            {
                const int * c = colors[i % 5];
                for (int tail = 0; tail < 4; ++tail)
                {
                    const float t = mAge - 0.08f - tail * 0.028f;
                    if (t <= 0) continue;
                    const float d = (110 + 170 * noise(i + 40)) * (1 - expf(-t * 3.2f)), a = i * 0.31416f + 0.5f * noise(i + 9) + t * 0.5f;
                    const float size = (17 - 3 * tail) * (0.6f + 0.6f * noise(i + 70));
                    glow(x + d * 1.25f * cosf(a), y + d * sinf(a) + 46 * t * t, size, size, (int) ((230 - 50 * tail) * fade), c[0], c[1], c[2]);
                }
            }
            r->SetTexBlend(BLEND_SRC_ALPHA, BLEND_ONE_MINUS_SRC_ALPHA);
            return;
        }

        const float out = 0.72f; //when the spark goes out
        const float dark = 1 - clamp01((mAge - out) / 0.55f);
        if (dark > 0) r->FillRect(0, 0, SCREEN_WIDTH_F, SCREEN_HEIGHT_F, SCREEN_COLOR((int) (255 * dark), 0, 0, 0));
        if (mAge < out)
        {
            const float left = 1 - mAge / out;
            const float flicker = 0.72f + 0.28f * sinf(mAge * 47) * sinf(mAge * 31 + 1);
            const float size = powf(left, 0.6f) * flicker;
            r->SetTexBlend(BLEND_SRC_ALPHA, BLEND_ONE);
            glow(x, y, 210 * size, 190 * size, (int) (190 * flicker), 255, 116, 44);
            glow(x, y, 74 * size + 5, 74 * size + 5, 255, 255, 226, 176);
        }
        else
        {
            //a last thread of smoke
            const float t = (mAge - out) / 1.2f;
            for (int i = 0; i < 9 && t < 1; ++i)
            {
                const float up = t * (26 + 11 * i);
                glow(x + (3 + 9 * t) * sinf(i * 0.8f + t * 4), y - up, 15 + 26 * t, 18 + 30 * t, (int) (62 * (1 - t)), 176, 176, 186);
            }
            r->SetTexBlend(BLEND_SRC_ALPHA, BLEND_ONE);
        }
        //embers fall from it and cool down
        for (int i = 0; i < 16; ++i)
        {
            const float born = 0.05f + 0.045f * i, t = (mAge - born) / (0.75f + 0.5f * noise(i));
            if (t <= 0 || t >= 1) continue;
            const float side = (noise(i + 20) - 0.5f) * 130;
            const float size = 8 * (1 - 0.6f * t);
            glow(x + side * t + 5 * sinf(t * 7 + i), y + 118 * t * t + 14 * t, size, size, (int) (230 * (1 - t)), 255, (int) (150 - 100 * t), 40);
        }
        r->SetTexBlend(BLEND_SRC_ALPHA, BLEND_ONE_MINUS_SRC_ALPHA);
    }
};

#endif
