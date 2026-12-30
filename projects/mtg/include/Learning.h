#ifndef WAGIC_LEARNING_H
#define WAGIC_LEARNING_H

#include "GameOptions.h"
#include "MTGDefinitions.h"
#include "PanelLook.h"

namespace Learning
{
    // The bit positions are saved per profile. Append new subjects at the end.
    enum Topic { RARITY, FOIL, MANA, FLYING, SET, COUNT,
        // What a new player has behind them. Without NEWCOMER nobody is led around: this player knew the game before
        NEWCOMER = 8, DUELED, PACK_OPENED, CARD_BOUGHT, DECK_CHANGED, NEW_CARD_DRAWN, SAW_COLLECTION, SAW_DRAFT, SAW_FRIEND,
        // The coach: how often the player did it alone, two bits each
        ALONE_LAND = 18, ALONE_ATTACK = 20, ALONE_HOME = 22, ALONE_CREATURE = 24 };
    inline bool enabled() { return !options[Options::NOGUIDANCE].number; }

    // Only write these flags. Saving all settings here would also persist
    // temporary changes such as the rules settings used in a friend duel.
    inline void remember(int tips, int newCard = options.newCard)
    {
        if ((tips == options.seenTips && newCard == options.newCard) || !options.profileOptions) return;
        options.seenTips = tips;
        options.newCard = newCard;
        std::ofstream file;
        if (JFileSystem::GetInstance()->openForWrite(file, options.profileFile("learning.txt")))
            file << options.seenTips << " " << options.newCard << "\n";
    }

    inline bool has(int topic) { return (options.seenTips & (1 << topic)) != 0; }
    inline void done(int topic) { remember(options.seenTips | (1 << topic)); }

    inline bool first(Topic topic)
    {
        if (!enabled() || !options.profileOptions || has(topic)) return false;
        done(topic);
        return true;
    }

    // A new player who wants to be shown around
    inline bool leads() { return enabled() && has(NEWCOMER); }
    inline void welcome() { remember(options.seenTips | (1 << NEWCOMER)); }
    // The icon of the main menu that glows: the next place to see
    inline bool shopCalls() { return leads() && has(DUELED) && !has(CARD_BOUGHT); }
    inline bool editorCalls() { return leads() && has(CARD_BOUGHT) && !has(DECK_CHANGED); }

    inline int alone(int what) { return (options.seenTips >> what) & 3; }
    inline void didAlone(int what) { if (alone(what) < 2) remember(options.seenTips + (1 << what)); }

    inline void note(float x, float y, float width, const char * title,
        const char * a, const char * b, const char * c = NULL)
    {
        using namespace PanelLook;
        const float h = c ? 79 : 63;
        JRenderer * r = JRenderer::GetInstance();
        r->FillRect(x,y,width,h,SCREEN_COLOR(255,15,13,16));
        r->FillRect(x,y,2,h,gold(205));
        write(_(title),x+10,y+6,1,gold(),JGETEXT_LEFT,width-17);
        write(_(a),x+10,y+26,.95f,white(),JGETEXT_LEFT,width-17);
        write(_(b),x+10,y+42,.95f,white(),JGETEXT_LEFT,width-17);
        if (c) write(ButtonHints::text(c),x+10,y+58,.95f,white(),JGETEXT_LEFT,width-17);
    }

    inline void flying(float x, float y, float width)
    {
        note(x,y,width,"Flying","Only creatures with","flying or reach can","block this attacker.");
    }

    inline void foil(float x, float y, float width)
    {
        note(x,y,width,"Your first foil","Binders > Special cards","Every copy of this printing","can shine in your decks.");
    }

    // The pages of the tab "Learn" of Play, after the mini duels: the name in the list, a title, and the text.
    // They can be read even if automatic guidance is disabled.
    inline const char * const * topic(int index)
    {
        static const char * const topics[][7] = {
            {"Rarity","Inside a booster","Most cards are common.","Look at the set symbol.","Silver often means uncommon,","gold means rare and","orange means mythic rare."},
            {"Foils","Your special binder","Open Collection, Binders,","then Special cards.","A foil finish applies to all","copies of that printing.","You keep it after a trade."},
            {"Mana balance","Casting your spells","Try 24 lands in a 60-card","deck. Match their colours","to the mana your spells","need. In the deck editor,","press {next} to check the mix."},
            {"Flying","Who can block?","Only creatures with flying","or reach can block a flyer.","A flyer can block creatures","without flying, too.","{view} shows card text."},
            {"New sets","After an unlock","The shop can now offer","cards and packs from the","new set. Open Collection,","then Binders to see which","cards you still need."}
        };
        return topics[index];
    }
}
#endif
