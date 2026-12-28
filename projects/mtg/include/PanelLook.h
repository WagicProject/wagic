#ifndef _PANELLOOK_H_
#define _PANELLOOK_H_

#include <JGE.h>
#include <JRenderer.h>
#include "MTGDefinitions.h"
#include "SimpleMenu.h"
#include "Translate.h"
#include "TranslateKeys.h"
#include "WFont.h"
#include "WResourceManager.h"
#include "utils.h"
#include <sstream>

/** How the new screens look: dark panels with gold writing on the game's background */
namespace PanelLook
{
    const float kCenter = SCREEN_WIDTH_F / 2;
    const float kHintY = 254;

    inline PIXEL_TYPE gold(int alpha = 255)
    {
        return SCREEN_COLOR(alpha, 242, 208, 122);
    }

    inline PIXEL_TYPE white(int alpha = 255)
    {
        return SCREEN_COLOR(alpha, 255, 255, 255);
    }

    inline PIXEL_TYPE grey(int alpha = 255)
    {
        return SCREEN_COLOR(alpha, 178, 176, 170);
    }

    inline void write(const string& text, float x, float y, float scale, PIXEL_TYPE color, int align = JGETEXT_LEFT, float maxWidth = 0)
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
        font->SetScale(DEFAULT_MAIN_FONT_SCALE);
        font->SetColor(white());
    }

    inline string with(const string& text, const string& name)
    {
        size_t at = text.find("%s");
        return at == string::npos ? text : text.substr(0, at) + name + text.substr(at + 2);
    }

    //Three dots that take turns: something is going on
    inline void renderDots(float x, float y, float time)
    {
        JRenderer * r = JRenderer::GetInstance();
        for (int i = 0; i < 3; ++i)
        {
            float wave = sinf(time * 4 - i * 0.9f);
            r->FillCircle(x + (i - 1) * 14, y, 3, gold(wave > 0 ? 90 + (int) (165 * wave) : 90));
        }
    }

    //The parchment behind the menus. One picture for all of them, kept loaded
    inline void renderParchment(int shade)
    {
        JRenderer * r = JRenderer::GetInstance();
        r->ClearScreen(SCREEN_COLOR(255, 0, 0, 0));
        JQuadPtr background = WResourceManager::Instance()->RetrieveQuad("pspmenupanel.jpg", 0, 0, 0, 0, "menu_parchment", RETRIEVE_MANAGE, TEXTURE_SUB_5551);
        if (background.get())
        {
            background->SetColor(ARGB(255, 190, 190, 190));
            r->RenderQuad(background.get(), 0, 0, 0, SCREEN_WIDTH_F / background->mWidth, SCREEN_HEIGHT_F / background->mHeight);
        }
        if (shade > 0)
            r->FillRect(0, 0, SCREEN_WIDTH_F, SCREEN_HEIGHT_F, SCREEN_COLOR(shade, 0, 0, 0));
    }

    inline void renderBackground(int shade)
    {
        renderParchment(shade);
    }

    //A text on as many lines as it needs, not lower than maxY. Returns the y after it
    inline float paragraph(const string& text, float x, float y, float width, float maxY = 234)
    {
        if (text.empty())
            return y;
        WFont * font = WResourceManager::Instance()->GetWFont(Fonts::MAIN_FONT);
        font->SetScale(DEFAULT_MAIN_FONT_SCALE);
        font->SetColor(white());
        std::stringstream lines(wordWrap(text, width, font->mFontID));
        string line;
        while (std::getline(lines, line) && y + 11 <= maxY)
        {
            font->DrawString(line.c_str(), x, y);
            y += 14;
        }
        return y;
    }

    //The bar at the top: the name of the screen in gothic, and on the right a few words or a place in the list
    inline void titleBar(const string& text, const string& right = "")
    {
        const float left = 16;
        JRenderer * r = JRenderer::GetInstance();
        r->FillRect(0, 0, SCREEN_WIDTH_F, 33, SCREEN_COLOR(120, 0, 0, 0));
        WFont * font = WResourceManager::Instance()->GetWFont(Fonts::OPTION_FONT);
        const float scale = 1.15f;
        font->SetScale(scale);
        const float width = font->GetStringWidth(text.c_str()), room = right.empty() ? 440.0f : 270.0f;
        if (width > room) font->SetScale(scale * room / width);
        font->SetColor(gold());
        font->DrawString(text.c_str(), left, 8);
        font->SetScale(DEFAULT_MAIN_FONT_SCALE);
        font->SetColor(white());
        if (right.size())
            write(right, SCREEN_WIDTH_F - left, 14, 1, white(), JGETEXT_RIGHT, 165);
        r->FillRect(0, 33, SCREEN_WIDTH_F, 1, SCREEN_COLOR(150, 138, 122, 88));
    }
}

#endif
