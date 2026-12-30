#ifndef _MENUSHEET_H_
#define _MENUSHEET_H_

#include "PanelLook.h"

/** The one look of the menus: parchment, a gothic title, the list on the left, what is under the cursor on the right,
    and what the buttons do at the bottom. There is one picture for all of them, and it stays loaded: going from one
    menu to another loads nothing. */
namespace MenuSheet
{
    const float kLeft = 16, kTop = 42, kHeight = 196;
    const float kListWidth = 190;
    const float kInfoX = 216, kInfoWidth = SCREEN_WIDTH_F - kInfoX - 16;
    const float kRow = 23, kMargin = 7;
    const int kRows = 8;
    const float kHintY = 254;

    inline PIXEL_TYPE ink(bool selected)
    {
        return selected ? PanelLook::white() : SCREEN_COLOR(255, 206, 203, 194);
    }

    inline void background(int shade = 0)
    {
        PanelLook::renderParchment(shade);
    }

    //The title, and on the right a few words or a place in the list
    inline void title(const string& text, const string& right = "")
    {
        PanelLook::titleBar(text, right);
    }

    //The title, and the tabs between the two buttons that change them. "low": where the screen leaves less room for them
    inline void tabs(const string& text, const char * const * names, int count, int selected, bool low = false)
    {
        const float line = low ? 6 : 11;
        if (!low)
            PanelLook::titleBar(text);
        else
        {
            JRenderer::GetInstance()->FillRect(0, 0, SCREEN_WIDTH_F, 21, SCREEN_COLOR(120, 0, 0, 0));
            WFont * gothic = WResourceManager::Instance()->GetWFont(Fonts::OPTION_FONT);
            gothic->SetScale(DEFAULT_MAIN_FONT_SCALE);
            gothic->SetColor(PanelLook::gold());
            gothic->DrawString(text.c_str(), kLeft, 3);
        }
        WFont * font = WResourceManager::Instance()->GetWFont(Fonts::MAIN_FONT);
        float x = SCREEN_WIDTH_F - kLeft - 8, all = 0;
        font->SetScale(1.1f);
        for (int i = 0; i < count; ++i)
            all += font->GetStringWidth(_(names[i]).c_str());
        //Long words, as in German, are written smaller
        const float room = SCREEN_WIDTH_F - 175, scale = 1.1f * MIN(1.0f, (room - 9 * count) / all);
        const float gap = MIN(18.0f, (room - all * scale / 1.1f) / count);
        ButtonHints::draw(JGE_BTN_NEXT, x + 1, line + 6, .45f);
        x -= 20;
        for (int i = count - 1; i >= 0; --i)
        {
            const string name = _(names[i]);
            font->SetScale(scale);
            const float width = font->GetStringWidth(name.c_str());
            x -= width;
            PanelLook::write(name, x, line + (1.1f - scale) * 6, scale, i == selected ? PanelLook::gold() : PanelLook::grey());
            if (i == selected)
                JRenderer::GetInstance()->FillRect(x, low ? 19 : 30, width, low ? 2 : 3, PanelLook::gold());
            x -= gap;
        }
        ButtonHints::draw(JGE_BTN_PREV, x - 6, line + 6, .45f);
    }

    inline void panel(float x = kLeft, float width = kListWidth)
    {
        SimpleMenu::RenderPanel(x, kTop, width, kHeight);
    }

    inline float rowY(int row)
    {
        return kTop + kMargin + row * kRow;
    }

    inline void highlight(float y, float x = kLeft, float width = kListWidth)
    {
        SimpleMenu::RenderHighlight(x + 4, y, width - 8, kRow - 1);
    }

    inline void row(const string& text, float y, bool selected, const string& mark = "", float x = kLeft, float width = kListWidth)
    {
        const float markWidth = mark.empty() ? 0 : 34;
        //a long name is written smaller, and then cut in the middle: names of a series differ at their end
        const float room = width - 28 - markWidth;
        WFont * font = WResourceManager::Instance()->GetWFont(Fonts::MAIN_FONT);
        font->SetScale(.92f);
        string shown = text;
        const size_t end = 7;
        if (neofont)
            while (shown.size() && font->GetStringWidth(shown.c_str()) > room) dropLastLetter(shown);
        else for (size_t start = text.size(); start > end + 4 && font->GetStringWidth(shown.c_str()) > room; )
            shown = text.substr(0, --start - end) + ".." + text.substr(text.size() - end);
        PanelLook::write(shown, x + 14, y + 4, 1.2f, ink(selected), JGETEXT_LEFT, room);
        if (mark.size())
            PanelLook::write(mark, x + width - 12, y + 5, 1, PanelLook::gold(), JGETEXT_RIGHT);
    }

    //How far down the list the rows on screen are
    inline void scrollbar(int first, int count, float x = kLeft, float width = kListWidth)
    {
        if (count <= kRows)
            return;
        JRenderer * r = JRenderer::GetInstance();
        const float height = kHeight - 12, part = MAX(10.0f, height * kRows / count);
        const float y = kTop + 6 + (height - part) * first / (count - kRows);
        r->FillRect(x + width - 4, kTop + 6, 2, height, SCREEN_COLOR(255, 70, 64, 50));
        r->FillRect(x + width - 4, y, 2, part, SCREEN_COLOR(255, 214, 178, 96));
    }

    inline void infoPanel()
    {
        SimpleMenu::RenderPanel(kInfoX, kTop, kInfoWidth, kHeight);
    }

    //A name, a line under it and a text. Returns the y after it
    inline float info(const string& name, const string& numbers, const string& text)
    {
        using namespace PanelLook;
        JRenderer * r = JRenderer::GetInstance();
        WFont * font = WResourceManager::Instance()->GetWFont(Fonts::MAIN_FONT);
        write(name, kInfoX + 12, kTop + 10, 1.4f, gold(), JGETEXT_LEFT, kInfoWidth - 24);
        float y = kTop + 34;
        if (numbers.size())
        {
            font->SetColor(grey());
            font->DrawString(numbers.c_str(), kInfoX + 12, y);
            y += 14 * (1 + std::count(numbers.begin(), numbers.end(), '\n'));
        }
        r->FillRect(kInfoX + 12, y + 3, kInfoWidth - 24, 1, SCREEN_COLOR(160, 92, 84, 66));
        return paragraph(text, kInfoX + 12, y + 11, kInfoWidth - 24);
    }

    //The buttons, one after the other from the left; the one that goes back is always on the right
    struct Hints
    {
        float x;
        Hints() : x(kLeft)
        {
            JRenderer::GetInstance()->FillRect(0, 246, SCREEN_WIDTH_F, 26, SCREEN_COLOR(140, 0, 0, 0));
        }
        Hints& add(JButton button, const string& text)
        {
            x = SimpleMenu::RenderButtonHint(button, text, x, kHintY);
            return *this;
        }
        void back(const string& text)
        {
            WFont * font = WResourceManager::Instance()->GetWFont(Fonts::MAIN_FONT);
            SimpleMenu::RenderButtonHint(JGE_BTN_SEC, text, SCREEN_WIDTH_F - kLeft - 17 - font->GetStringWidth(text.c_str()), kHintY);
        }
    };
}

#endif
