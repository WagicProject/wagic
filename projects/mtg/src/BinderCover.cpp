#include "PrecompiledHeader.h"

#include "BinderCover.h"
#include "MTGCard.h"

namespace
{
    //Where the parts are in the pictures: the leather, the gold frame, and what is in the window without art
    struct Sheet
    {
        const char * file;
        float width, height, line;
        float windowX, windowY, windowWidth, windowHeight;
        float blankX, blankY, blankWidth, blankHeight;
    };
    const Sheet kSheets[] = {
        { "binder_mine.png", 56, 75, 126, 10, 5, 42, 48, 115, 126, 42, 48 },
        { "binder_mine.png", 92, 123, 1, 17, 9, 67, 77, 187, 1, 67, 77 },
        { "binder_mine_big.png", 126, 168, 1, 22, 12, 94, 107, 1, 171, 74, 84 },
    };
}

float BinderCover::widthOf(Size size)
{
    return kSheets[size].width;
}

float BinderCover::heightOf(Size size)
{
    return kSheets[size].height;
}

void BinderCover::load()
{
    if (mLetters.size())
        return;
    mLetters.resize(256);
    string places;
    if (JFileSystem::GetInstance()->readIntoString(WResourceManager::Instance()->graphicsFile("binder_letters.txt"), places))
    {
        std::stringstream lines(places);
        int code;
        Letter letter;
        while (lines >> code >> letter.x >> letter.y >> letter.width >> letter.advance)
            if (code >= 0 && code < 256) mLetters[code] = letter;
    }
}

float BinderCover::widthIn(const string& text) const
{
    float width = 0;
    for (size_t i = 0; i < text.size(); ++i)
        width += mLetters[(unsigned char) text[i]].advance;
    return width;
}

//Letters of gold leaf: the edge of the hollow they lie in, then the leaf, lit from above
void BinderCover::write(JTexture * sheet, const string& text, float centre, float y, float wide, float high, int shade)
{
    JRenderer * r = JRenderer::GetInstance();
    const PIXEL_TYPE lit = SCREEN_COLOR(255, shade, 230 * shade / 255, 160 * shade / 255);
    const PIXEL_TYPE dim = SCREEN_COLOR(255, 214 * shade / 255, 164 * shade / 255, 84 * shade / 255);
    for (int leaf = 0; leaf < 2; ++leaf)
    {
        float x = centre - widthIn(text) * wide / 2;
        for (size_t i = 0; i < text.size(); ++i)
        {
            const Letter& letter = mLetters[(unsigned char) text[i]];
            if (letter.width)
            {
                JQuad quad(sheet, letter.x, letter.y, letter.width, 20);
                if (leaf)
                    for (int corner = 0; corner < 4; ++corner) //top left, bottom left, top right, bottom right
#ifdef PSP
                        quad.mColor[corner] = corner % 2 ? dim : lit;
#else
                        quad.mColor[corner].color = corner % 2 ? dim : lit;
#endif
                else
                    quad.SetColor(SCREEN_COLOR(190, 0, 0, 0));
                const float off = leaf ? 0 : -0.6f;
                r->RenderQuad(&quad, x + off, y + off, 0, wide, high);
            }
            x += letter.advance * wide;
        }
    }
}

//Measured on the small cover, 56x75
bool BinderCover::render(const string& name, const int * dye, MTGCard * card, float x, float top, Size size, bool chosen, CoverArt& art, bool ask, bool small)
{
    JRenderer * r = JRenderer::GetInstance();
    const Sheet& made = kSheets[size];
    const float width = made.width, height = made.height, scale = width / 56;
    const int light = chosen ? 125 : 100, shade = chosen ? 255 : 215;
    JQuadPtr sheet = WResourceManager::Instance()->RetrieveTempQuad(made.file);
    if (!sheet.get())
        return false;
    JQuad cover(sheet->mTex, 1, made.line, width, height);
    cover.SetColor(SCREEN_COLOR(255, std::min(255, dye[0] * light / 100), std::min(255, dye[1] * light / 100), std::min(255, dye[2] * light / 100)));
    r->RenderQuad(&cover, x, top);

    const float left = x + 10.2f * scale, up = top + 5.7f * scale, wide = 41.1f * scale, deep = 46.6f * scale;
    CoverArt::Art shown;
    const bool there = art.find(card, CoverArt::WINDOW, wide, deep, shown, ask, small);
    if (!there || shown.alpha < 255)
    {
        //nothing in it, or the art is still on its way: a star on dark leather
        JQuad blank(sheet->mTex, made.blankX, made.blankY, made.blankWidth, made.blankHeight);
        blank.SetColor(SCREEN_COLOR(255, shade, shade, shade));
        r->RenderQuad(&blank, x + made.windowX, top + made.windowY, 0, made.windowWidth / made.blankWidth, made.windowHeight / made.blankHeight);
    }
    if (there)
    {
        JQuad quad(shown.texture, shown.x, shown.y, shown.width, shown.height);
        quad.SetColor(SCREEN_COLOR(shown.alpha, shade, shade, shade));
        r->RenderQuad(&quad, left, up, 0, wide / shown.width, deep / shown.height);
    }
    JQuad frame(sheet->mTex, width + 2, made.line, width, height);
    frame.SetColor(SCREEN_COLOR(255, shade, shade, shade));
    r->RenderQuad(&frame, x, top);

    JQuadPtr letters = WResourceManager::Instance()->RetrieveTempQuad("binder_letters.png");
    if (!letters.get() || mLetters.size() < 256) return true;
    //a name that is too long for one line goes on two, split where both are about as long
    const float room = 45, normal = 0.6f; //the letters are made for a size of 16
    string first = name, second;
    if (widthIn(first) * normal > room * 1.15f)
    {
        float best = widthIn(name);
        for (size_t at = name.find(' '); at != string::npos; at = name.find(' ', at + 1))
        {
            const string a = name.substr(0, at), b = name.substr(at + 1);
            const float longer = std::max(widthIn(a), widthIn(b));
            if (longer >= best) continue;
            best = longer;
            first = a;
            second = b;
        }
    }
    const float longest = std::max(1.f, std::max(widthIn(first), widthIn(second)));
    const float letter = std::min(second.empty() ? normal : 0.52f, room / longest);
    const float tall = std::min(second.empty() ? normal : 0.52f, letter * 1.4f); //long words are narrower, not only smaller
    const float centre = x + 31 * scale;
    //the middle of a small letter is 11 below the top of its row
    if (second.empty())
        write(letters->mTex, first, centre, top + (63 - 10.5f * tall) * scale, letter * scale, tall * scale, shade);
    else
    {
        write(letters->mTex, first, centre, top + (59.3f - 10.5f * tall) * scale, letter * scale, tall * scale, shade);
        write(letters->mTex, second, centre, top + (67.7f - 10.5f * tall) * scale, letter * scale, tall * scale, shade);
    }
    return true;
}
