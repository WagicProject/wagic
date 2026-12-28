/*
 * SimplePopup.cpp
 *
 *  Created on: Nov 18, 2010
 *      Author: Michael
 *  The details of a deck: how many cards of each kind, and what they cost. Triangle or Cross close it
 */

#include "PrecompiledHeader.h"
#include "SimplePopup.h"
#include "GameApp.h"
#include "DeckStats.h"
#include "DeckManager.h"
#include "InteractiveButton.h"
#include "MenuSheet.h"

SimplePopup::SimplePopup(int id, JGuiListener* listener, const int, const char *, DeckMetaData* deckMetaData, MTGAllCards * collection, float cancelX, float cancelY) :
    JGuiController(JGE::GetInstance(), id, listener), mDeckInformation(NULL), mStatsWrapper(NULL), mClosed(false), mCollection(collection)
{
    mCount = 1; // a hack to ensure the menus do book keeping correctly.  Since we aren't adding items to the menu, this is required
    JGuiController::Add(NEW InteractiveButton(this, kDismissButtonId, Fonts::MAIN_FONT, "Detailed Info", cancelX, cancelY, JGE_BTN_CANCEL), true);
    Update(deckMetaData);
}

void SimplePopup::Render()
{
    using namespace PanelLook;
    mClosed = false;
    JRenderer * r = JRenderer::GetInstance();
    char text[64];
    MenuSheet::background();
    snprintf(text, sizeof(text), _("%i cards").c_str(), mStatsWrapper->cardCount);
    MenuSheet::title(_(mDeckInformation->getName()), text);

    const StatsWrapper& stats = *mStatsWrapper;
    const char * const labels[] = { "Creatures", "Instants", "Sorceries", "Enchantments", "Artifacts", "Lands" };
    const int counts[] = { stats.countCreatures, stats.countInstants, stats.countSorceries, stats.countEnchantments, stats.countArtifacts, stats.countLands };
    MenuSheet::panel();
    float y = MenuSheet::rowY(0);
    for (int i = 0; i < 6; ++i, y += MenuSheet::kRow)
    {
        snprintf(text, sizeof(text), "%i", counts[i]);
        MenuSheet::row(_(labels[i]), y, false, text);
    }
    //the lands of each colour, one after the other
    float x = MenuSheet::kLeft + 21;
    for (int i = Constants::MTG_COLOR_ARTIFACT; i <= Constants::MTG_COLOR_WHITE; ++i)
    {
        const int lands = stats.countLandsPerColor[i] + stats.countBasicLandsPerColor[i];
        if (!lands)
            continue;
        r->RenderQuad(manaIcons[i].get(), x, y + 14, 0, 0.5f, 0.5f);
        snprintf(text, sizeof(text), "%i", lands);
        write(text, x + 9, y + 7, 1, grey());
        x += 29;
    }

    //how many cards for each cost
    MenuSheet::infoPanel();
    const float left = MenuSheet::kInfoX + 12, width = MenuSheet::kInfoWidth - 24, base = MenuSheet::kTop + 128, high = 72;
    write(_("Mana cost of the cards"), left, MenuSheet::kTop + 10, 1.2f, gold(), JGETEXT_LEFT, width);
    const int columns = Constants::STATS_MAX_MANA_COST + 1;
    int most = 1;
    for (int i = 0; i < columns; ++i)
        most = MAX(most, stats.countCardsPerCost[i]);
    const float step = width / columns;
    for (int i = 0; i < columns; ++i)
    {
        const float height = high * stats.countCardsPerCost[i] / most, middle = left + step * (i + 0.5f);
        if (stats.countCardsPerCost[i])
        {
            r->FillRect(middle - 7, base - height, 14, height, SCREEN_COLOR(255, 196, 152, 70));
            snprintf(text, sizeof(text), "%i", stats.countCardsPerCost[i]);
            write(text, middle, base - height - 13, 1, white(), JGETEXT_CENTER);
        }
        snprintf(text, sizeof(text), i == columns - 1 ? "%i+" : "%i", i);
        write(text, middle, base + 5, 1, grey(), JGETEXT_CENTER);
    }
    r->FillRect(left, base, width, 1, SCREEN_COLOR(160, 92, 84, 66));
    const char * const averages[] = { "Average cost", "Average cost of creatures" };
    const float values[] = { stats.avgManaCost, stats.avgCreatureCost };
    for (int i = 0; i < 2; ++i)
    {
        snprintf(text, sizeof(text), "%.1f", values[i]);
        write(_(averages[i]), left, base + 27 + i * 17, 1.05f, grey(), JGETEXT_LEFT, width - 40);
        write(text, left + width, base + 27 + i * 17, 1.05f, gold(), JGETEXT_RIGHT);
    }
    MenuSheet::Hints().back(_("Back"));
}

void SimplePopup::Update(DeckMetaData* selectedDeck)
{
    mDeckInformation = selectedDeck;
    // get the information from the cache, if it doesn't exist create an entry
    mStatsWrapper = DeckManager::GetInstance()->getExtendedDeckStats( mDeckInformation, mCollection, (mDeckInformation->getFilename().find("baka") != string::npos) );
}

void SimplePopup::Update(float)
{
    JButton key = mEngine->ReadButton();
    CheckUserInput(key == JGE_BTN_SEC ? JGE_BTN_CANCEL : key); //both close it
}

void SimplePopup::Close()
{
    mClosed = true;
    mCount = 0;
}

SimplePopup::~SimplePopup(void)
{
    mCount = 0; //there is no such object: see the constructor
}
