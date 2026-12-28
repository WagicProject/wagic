#include "PrecompiledHeader.h"

#include "MenuSound.h"
#include "GameOptions.h"
#include "JGui.h"
#include "WResourceManager.h"

namespace
{
    const char * const kFiles[MenuSound::COUNT] = {
        "menu_move.wav", "list_move.wav", "menu_choose.wav", "menu_back.wav", "tab_turn.wav", "menu_change.wav",
        "menu_denied.wav", "card_slide.wav", "card_place.wav", "card_out.wav", "binder_open.wav", "binder_close.wav" };
    const int kGap = 45; //milliseconds. One press can go through two lists: it is heard once

    void fromList(int what)
    {
        MenuSound::play(what == JGuiController::SOUND_CHOOSE ? MenuSound::CHOOSE : what == JGuiController::SOUND_BACK ? MenuSound::BACK : MenuSound::MOVE);
    }
}

void MenuSound::play(Kind kind)
{
    if (options[Options::NOMENUSOUNDS].number || options[Options::SFXVOLUME].number <= 0)
        return;
    //what happens to a card or a binder is heard together with the press that did it
    if (kind < CARD)
    {
        static int last = 0;
        const int now = (int) JGEGetTime();
        if (now >= last && now - last < kGap)
            return;
        last = now;
    }
    if (kind != CARD)
    {
        WResourceManager::Instance()->PlaySample(kFiles[kind]);
        return;
    }
    //no two cards in a row sound the same. (Not with rand(): this is also heard in duels, and both players of a friend duel need the same dice)
    static const char * const slides[] = { "card_slide.wav", "card_slide_2.wav", "card_slide_3.wav" };
    static const unsigned char order[] = { 0, 1, 2, 0, 2, 1, 2 };
    static int at = 0;
    at = (at + 1) % (int) sizeof(order);
    WResourceManager::Instance()->PlaySample(slides[order[at]]);
}

void MenuSound::listen()
{
    JGuiController::sSound = fromList;
}
