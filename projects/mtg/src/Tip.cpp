#include "PrecompiledHeader.h"

#include "Tip.h"
#include "MenuSound.h"
#include "Speech.h"
#include "Translate.h"

void Tip::say(const char * text, bool next)
{
    if (text != mText)
        mTime = 0;
    mText = text;
    mNext = next;
}

bool Tip::reads(JButton key)
{
    if (!waits() || key != JGE_BTN_OK || mTime < Speech::kFadeIn)
        return false;
    MenuSound::play(MenuSound::TAB);
    return true;
}

void Tip::render(float x, float y, float width) const
{
    if (mText)
        Speech::say(_(mText), x, y, width, mTime, mNext);
}
