#include "PrecompiledHeader.h"
#include "DeckEditorMenu.h"
#include "DeckDataWrapper.h"
#include "DeckStats.h"
#include "MTGDeck.h"
#include "MenuSheet.h"
#include "Translate.h"

DeckEditorMenu::DeckEditorMenu(int id, JGuiListener* listener, int fontId, const string& _title, DeckDataWrapper *_selectedDeck, StatsWrapper *stats) :
    DeckMenu(id, listener, fontId, _title), selectedDeck(_selectedDeck), stw(stats)
{
    mShowDetailsScreen = false;
    if (selectedDeck)
        setSubtitle(selectedDeck->parent->meta_name);
}

//What is in the deck that is open
void DeckEditorMenu::renderMore(float y)
{
    using namespace PanelLook;
    if (!stw || !selectedDeck)
        return;
    const char * labels[] = { "Cards in deck", "Lands", "Creatures", "Sideboard" };
    const int values[] = { stw->cardCount, stw->countLands, stw->countCreatures, (int) selectedDeck->parent->Sideboard.size() };
    const float x = MenuSheet::kInfoX + 12, right = MenuSheet::kInfoX + MenuSheet::kInfoWidth - 12;
    y = MAX(y + 6, MenuSheet::kTop + 92);
    for (int i = 0; i < 4; ++i, y += 19)
    {
        char count[16];
        snprintf(count, sizeof(count), "%i", values[i]);
        write(_(labels[i]), x, y, 1.1f, grey(), JGETEXT_LEFT, 170);
        write(count, right, y, 1.1f, gold(), JGETEXT_RIGHT);
    }
    write(ButtonHints::text("Press {next} while editing for stats"), x, MenuSheet::kTop + MenuSheet::kHeight - 20, 1, grey(), JGETEXT_LEFT, MenuSheet::kInfoWidth - 24);
}

DeckEditorMenu::~DeckEditorMenu()
{
}
