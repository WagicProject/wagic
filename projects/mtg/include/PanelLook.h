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

/** How the screens that go online look ("Play a friend" and others): one dark panel with gold writing on the game's background */
namespace PanelLook
{
    const float kPanelX = 60, kPanelY = 44, kPanelWidth = 360, kPanelHeight = 196;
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

    //A longer text, centered, on as many lines as it needs (up to maxLines). Returns the y under it
    inline float writeLines(const string& text, float y, float scale, PIXEL_TYPE color, int maxLines, float lineHeight = 16)
    {
        WFont * font = WResourceManager::Instance()->GetWFont(Fonts::MAIN_FONT);
        font->SetScale(scale);
        vector<string> lines;
        std::stringstream wrapped(wordWrap(text, kPanelWidth - 36, font->mFontID));
        for (string line; std::getline(wrapped, line); ) lines.push_back(line);
        if ((int) lines.size() > maxLines)
        {
            lines.resize(maxLines);
            lines.back() += " ...";
        }
        for (size_t i = 0; i < lines.size(); ++i, y += lineHeight)
            write(lines[i], kCenter, y, scale, color, JGETEXT_CENTER, kPanelWidth - 24);
        return y;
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

    //The background, the name of the screen, a few words at the right, and the empty panel
    inline void renderFrame(const string& title, const string& right)
    {
        renderBackground(110);
        JRenderer * r = JRenderer::GetInstance();
        titleBar(title, right);
        SimpleMenu::RenderPanel(kPanelX, kPanelY, kPanelWidth, kPanelHeight);
        r->FillRect(0, 246, SCREEN_WIDTH_F, 26, SCREEN_COLOR(140, 0, 0, 0));
    }

    //Numbered steps: what the player has to do outside the game
    inline void renderSteps(const string& title, const char * const * steps, int count, const string& after)
    {
        write(title, kCenter, kPanelY + 14, 1.15f, gold(), JGETEXT_CENTER, kPanelWidth - 24);
        for (int i = 0; i < count; ++i)
        {
            const char number[2] = { (char) ('1' + i), 0 };
            const float y = kPanelY + 50 + i * 27;
            JRenderer::GetInstance()->FillCircle(kPanelX + 26, y + 7, 9, SCREEN_COLOR(255, 96, 76, 40));
            write(number, kPanelX + 26, y, 1, white(), JGETEXT_CENTER);
            write(ButtonHints::text(steps[i]), kPanelX + 44, y, 1, white(230), JGETEXT_LEFT, kPanelWidth - 60);
        }
        write(after, kCenter, kPanelY + 168, 0.9f, grey(), JGETEXT_CENTER, kPanelWidth - 24);
    }
}

#endif
