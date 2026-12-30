#include "PrecompiledHeader.h"

#include "Speech.h"
#include "PanelLook.h"

namespace
{
    const float kLine = 16, kBorder = 7, kNextHeight = 17;

    void split(const string& text, float width, vector<string>& rows)
    {
        WFont * font = WResourceManager::Instance()->GetWFont(Fonts::MAIN_FONT);
        font->SetScale(DEFAULT_MAIN_FONT_SCALE);
        std::stringstream lines(wordWrap(ButtonHints::text(text.c_str()), width - 20, font->mFontID));
        string row;
        while (std::getline(lines, row))
            rows.push_back(row);
    }

    float heightOf(size_t rows, bool next)
    {
        return 2 * kBorder + kLine * (float) rows + (next ? kNextHeight : 0);
    }
}

float Speech::height(const string& text, float width, bool next)
{
    vector<string> rows;
    split(text, width, rows);
    return heightOf(rows.size(), next);
}

float Speech::say(const string& text, float x, float y, float width, float time, bool next, float wrong)
{
    vector<string> rows;
    split(text, width, rows);
    const float height = heightOf(rows.size(), next), come = MIN(1.0f, time / kFadeIn);
    if (wrong > 0)
        x += 4 * sinf(wrong * 50);
    y += 6 * (1 - come);
    JRenderer * r = JRenderer::GetInstance();
    r->FillRect(x, y, width, height, SCREEN_COLOR((int) (236 * come), 13, 15, 23));
    r->DrawRect(x, y, width, height, PanelLook::gold((int) (216 * come)));
    float at = y + kBorder + 1;
    for (size_t i = 0; i < rows.size(); ++i, at += kLine)
        PanelLook::write(rows[i], x + width / 2, at, 1, wrong > 0 ? PanelLook::gold() : PanelLook::white((int) (255 * come)), JGETEXT_CENTER, width - 12);
    if (next)
        SimpleMenu::RenderButtonHint(JGE_BTN_OK, _("Next"), x + width / 2 - 22, y + height - 17);
    return height;
}

void Speech::glow(float x, float y, float width, float height, float time, int dark)
{
    JRenderer * r = JRenderer::GetInstance();
    if (dark)
    {
        const PIXEL_TYPE shade = SCREEN_COLOR((int) (dark * MIN(1.0f, time / kFadeIn)), 0, 0, 0);
        const float left = MAX(0.0f, x - 3), top = MAX(0.0f, y - 3), right = x + width + 3, bottom = y + height + 3;
        r->FillRect(0, 0, SCREEN_WIDTH_F, top, shade);
        r->FillRect(0, bottom, SCREEN_WIDTH_F, SCREEN_HEIGHT_F - bottom, shade);
        r->FillRect(0, top, left, bottom - top, shade);
        r->FillRect(right, top, SCREEN_WIDTH_F - right, bottom - top, shade);
    }
    const float wave = 0.5f + 0.5f * sinf(time * 4.5f);
    for (int i = 0; i < 6; ++i)
    {
        const float out = 1 + i * (0.8f + 0.5f * wave);
        r->DrawRect(x - out, y - out, width + 2 * out, height + 2 * out, SCREEN_COLOR((int) ((255 - 38 * i) * (0.6f + 0.4f * wave)), 255, 222, 120));
    }
}
