#include "PrecompiledHeader.h"
#include "MenuSound.h"

#include "DraftView.h"
#include "Binders.h"
#include "CardGui.h"
#include "CardPrimitive.h"
#include "GameApp.h"
#include "GameOptions.h"
#include "MTGDeck.h"
#include "PlayerData.h"
#include "MenuSheet.h"
#include "Pos.h"
#include "Subtypes.h"

#include <algorithm>
#include <set>

using namespace PanelLook;
using namespace DraftLook;

namespace
{
    const float kStackX = 14, kStackStep = 42, kStackScale = 0.9f;

    MTGCard * cardOf(int id)
    {
        return MTGCollection()->getCardById(id);
    }

    int costOf(int id)
    {
        MTGCard * card = cardOf(id);
        return card && !card->data->hasType(Subtypes::TYPE_LAND) ? card->data->getManaCost()->getConvertedCost() : 0;
    }

    //1 to 5, 6 for more than one colour, 7 for none
    int colorOf(int id)
    {
        MTGCard * card = cardOf(id);
        int color = 7;
        for (int i = 1; card && i < 6; ++i)
            if (card->data->hasColor(i))
                color = color == 7 ? i : 6;
        return color;
    }

    bool sortCards(int a, int b)
    {
        if (costOf(a) != costOf(b)) return costOf(a) < costOf(b);
        if (colorOf(a) != colorOf(b)) return colorOf(a) < colorOf(b);
        return a < b;
    }

    void icon(int color, float x, float y, float scale)
    {
        if (color >= 0 && color < (int) manaIcons.size() && manaIcons[color].get())
        {
            manaIcons[color]->SetColor(ARGB(255, 255, 255, 255));
            JRenderer::GetInstance()->RenderQuad(manaIcons[color].get(), x, y, 0, scale, scale);
        }
    }

}

/*---------------- what the draft screens share -----------------*/

string DraftLook::numbers(const char * text, int one, int two)
{
    char line[128];
    snprintf(line, sizeof(line), _(text).c_str(), one, two);
    return line;
}

void DraftLook::sound(const char * name)
{
    if (options[Options::SFXVOLUME].number > 0)
        WResourceManager::Instance()->PlaySample(name);
}

//Cards that were drafted belong to the player now; the new ones wait in the binders
bool DraftLook::keep(const vector<int>& cards, const vector<int>& foils, const string& draft, size_t already)
{
    if (cards.empty())
        return true;
    PlayerData data(MTGCollection());
    string text; //a collection that can't be read just now looks empty: these cards must not take its place
    if (data.collection->cards.empty() && !JFileSystem::GetInstance()->readIntoString(options.profileFile(PLAYER_COLLECTION), text))
        return false;
    if (draft.size())
    {
        //with the receipts of the trades
        const string receipt = "#SWAP:" + draft + ".";
        vector<string>& receipts = data.collection->tradeReceipts;
        for (size_t i = receipts.size(); i-- > 0;)
            if (receipts[i].compare(0, receipt.size(), receipt) == 0)
            {
                already = std::max(already, (size_t) atoi(receipts[i].c_str() + receipt.size()));
                receipts.erase(receipts.begin() + i);
            }
        if (already >= cards.size())
            return true;
        std::ostringstream number;
        number << cards.size();
        receipts.push_back(receipt + number.str());
    }
    std::set<string> names;
    for (map<int, int>::iterator it = data.collection->cards.begin(); it != data.collection->cards.end(); ++it)
    {
        MTGCard * card = it->second > 0 ? cardOf(it->first) : NULL;
        if (card && card->data) names.insert(card->data->name);
    }
    vector<int> fresh;
    for (size_t i = already; i < cards.size(); ++i)
    {
        MTGCard * card = cardOf(cards[i]);
        if (!card)
            continue;
        if (names.insert(card->data->name).second)
            fresh.push_back(card->getMTGId());
        data.collection->add(card);
    }
    data.collection->foilPrintings.insert(foils.begin(), foils.end());
    BinderData::noteNewCards(fresh);
    return data.save() != 0;
}

namespace
{
    //A foil is printed in richer inks. The small pictures are the same
    int inkOf(bool foil)
    {
        return foil && !options[Options::NOFOILEFFECTS].number ? TEXTURE_SUB_FOIL : CACHE_NORMAL;
    }
}

//Loads one picture. False: it was there already, or there is none
bool DraftLook::fetch(int id, bool thumb, bool foil)
{
    const int ink = thumb ? CACHE_NORMAL : inkOf(foil);
    MTGCard * card = cardOf(id);
    WResourceManager * pictures = WResourceManager::Instance();
    if (!card || options[Options::DISABLECARDS].number)
        return false;
    if (pictures->IsThreaded())
    {
        pictures->RetrieveCard(card, thumb ? RETRIEVE_THUMB : RETRIEVE_NORMAL, ink);
        return false;
    }
    if (pictures->RetrieveCard(card, RETRIEVE_EXISTING, thumb ? (int) TEXTURE_SUB_THUMB : ink).get() || pictures->RetrieveError() == CACHE_ERROR_404)
        return false;
    pictures->RetrieveCard(card, thumb ? RETRIEVE_THUMB : RETRIEVE_NORMAL, ink);
    return true;
}

void DraftLook::renderThumb(int id, float x, float y, float scale, int alpha, bool dark, bool foil)
{
    MTGCard * card = cardOf(id);
    if (!card)
        return;
    JRenderer * r = JRenderer::GetInstance();
    WResourceManager * pictures = WResourceManager::Instance();
    const float width = MTG_MINIIMAGE_WIDTH * scale, height = MTG_MINIIMAGE_HEIGHT * scale;
    JQuadPtr quad;
    bool known = false; //there is no picture of it
    if (options[Options::DISABLECARDS].number)
        known = true;
    else if (pictures->IsThreaded())
        quad = pictures->RetrieveCard(card, RETRIEVE_THUMB);
    else
    {
        quad = pictures->RetrieveCard(card, RETRIEVE_EXISTING, TEXTURE_SUB_THUMB);
        known = !quad.get() && pictures->RetrieveError() == CACHE_ERROR_404;
    }
    const bool own = quad.get() != NULL;
    if (!own)
        quad = known ? CardGui::AlternateThumbQuad(card) : pictures->GetQuad(kGenericCardThumbnailID);
    const int light = dark ? 95 : 255;
    if (quad.get())
    {
        quad->SetColor(ARGB(alpha, light, light, light));
        const float hotX = quad->mHotSpotX, hotY = quad->mHotSpotY;
        quad->SetHotSpot(quad->mWidth / 2, quad->mHeight / 2);
        r->RenderQuad(quad.get(), x + width / 2, y + height / 2, 0, width / quad->mWidth, height / quad->mHeight);
        if (foil && own && alpha > 40)
            CardGui::DrawFoil(quad.get(), x + width / 2, y + height / 2, 0, width / quad->mWidth, height / quad->mHeight, alpha);
        quad->SetHotSpot(hotX, hotY);
        quad->SetColor(ARGB(255, 255, 255, 255));
    }
    else
        r->FillRect(x, y, width, height, SCREEN_COLOR(alpha, 40, 40, 46));
    if (known)
        write(_(card->data->name), x + 2, y + 2, 0.8f, white(alpha), JGETEXT_LEFT, width - 4);
}

//The card under the cursor. Until its picture is there, the small one stands in for it
void DraftLook::renderBig(int id, float x, bool foil)
{
    MTGCard * card = cardOf(id);
    if (!card)
        return;
    WResourceManager * pictures = WResourceManager::Instance();
    const bool words = options[Options::DISABLECARDS].number != 0;
    if (!words && !pictures->IsThreaded() && !pictures->RetrieveCard(card, RETRIEVE_EXISTING, inkOf(foil)).get() && pictures->RetrieveError() != CACHE_ERROR_404)
    {
        const float scale = kBigHeight / MTG_MINIIMAGE_HEIGHT;
        renderThumb(id, x - MTG_MINIIMAGE_WIDTH * scale / 2, kBigY - kBigHeight / 2, scale, 255, false, foil);
        return;
    }
    CardGui::DrawCard(card, Pos(x, kBigY, kBigHeight / 250, 0, 255), words ? DrawMode::kText : DrawMode::kNormal, false, true, false, foil);
}

//On the right edge: how many cards of each colour, and how many creatures
void DraftLook::renderCounts(const vector<int>& cards, int lands)
{
    int colors[8] = { 0, 0, 0, 0, 0, 0, 0, 0 }, creatures = 0;
    for (size_t i = 0; i < cards.size(); ++i)
    {
        MTGCard * card = cardOf(cards[i]);
        if (!card)
            continue;
        for (int color = 1; color < 6; ++color)
            if (card->data->hasColor(color)) ++colors[color];
        if (colorOf(cards[i]) == 7) ++colors[0];
        if (DraftBrain::isCreature(card)) ++creatures;
    }
    SimpleMenu::RenderPanel(kSideX - 2, kGridY, 60, 200);
    float y = kGridY + 14;
    for (int i = 0; i < 6; ++i, y += 19)
    {
        const int color = i < 5 ? kShown[i] : 0;
        icon(color, kSideX + 14, y, 0.48f);
        write(numbers("%i", colors[color]), kSideX + 46, y - 7, 1.2f, colors[color] ? white() : grey(130), JGETEXT_RIGHT);
    }
    write(_("Creatures"), kSideX + 28, y - 4, 0.9f, grey(), JGETEXT_CENTER, 52);
    write(numbers("%i", creatures), kSideX + 28, y + 8, 1.2f, white(), JGETEXT_CENTER);
    if (lands >= 0)
    {
        const int all = (int) cards.size() + lands;
        write(_("Deck"), kSideX + 28, y + 30, 0.9f, grey(), JGETEXT_CENTER, 52);
        write(numbers("%i of 40", all), kSideX + 28, y + 42, 1.1f, all < DraftDeck::SIZE ? SCREEN_COLOR(255, 236, 120, 92) : gold(), JGETEXT_CENTER, 54);
    }
    else
    {
        write(_("Taken"), kSideX + 28, y + 30, 0.9f, grey(), JGETEXT_CENTER, 52);
        write(numbers("%i", (int) cards.size()), kSideX + 28, y + 42, 1.2f, white(), JGETEXT_CENTER);
    }
}

void DraftLook::renderColors(const DraftDeck& deck, float x, float y)
{
    for (int i = 0; i < 5; ++i)
        if (deck.lands[kShown[i]])
        {
            icon(kShown[i], x, y, 0.45f);
            x += 16;
        }
}

/*---------------- the deck -----------------*/

DraftView::DraftView() :
    mPool(NULL), mDeck(NULL), mBrain(NULL), mFoils(NULL), mPage(PAGE_DECK), mColumn(0), mRow(0), mLandRow(0), mStill(0), mNote(0)
{
}

bool DraftView::isFoil(int id) const
{
    return mFoils && std::find(mFoils->begin(), mFoils->end(), id) != mFoils->end();
}

void DraftView::open(const vector<int> * pool, DraftDeck * deck, const DraftBrain * brain)
{
    mPool = pool;
    mDeck = deck;
    mBrain = brain;
    mPage = PAGE_DECK;
    mColumn = mRow = mLandRow = 0;
    mStill = mNote = 0;
    stack();
}

void DraftView::close()
{
    mPool = NULL;
    mDeck = NULL;
    for (int i = 0; i < COLUMNS; ++i)
        mStacks[i].clear();
}

void DraftView::update(float dt)
{
    mStill += dt;
    if (mNote > 0) mNote -= dt;
}

bool DraftView::load()
{
    for (int i = 0; i < COLUMNS; ++i)
        for (size_t c = 0; c < mStacks[i].size(); ++c)
            if (fetch(mStacks[i][c], true))
                return true;
    return mStill >= 0.1f && selected() && fetch(selected(), false, isFoil(selected()));
}

int DraftView::selected() const
{
    if (mDeck && mPage == PAGE_LANDS)
        return 0;
    return mColumn < COLUMNS && mRow < (int) mStacks[mColumn].size() ? mStacks[mColumn][mRow] : 0;
}

//The cards of this page in six stacks, by what they cost
void DraftView::stack()
{
    vector<int> cards = (*mPool);
    if (mDeck)
    {
        if (mPage == PAGE_DECK)
            cards = mDeck->cards;
        else
            for (size_t i = 0; i < mDeck->cards.size(); ++i)
            {
                vector<int>::iterator it = std::find(cards.begin(), cards.end(), mDeck->cards[i]);
                if (it != cards.end()) cards.erase(it);
            }
    }
    std::sort(cards.begin(), cards.end(), sortCards);
    for (int i = 0; i < COLUMNS; ++i)
        mStacks[i].clear();
    for (size_t i = 0; i < cards.size(); ++i)
        mStacks[std::max(1, std::min((int) COLUMNS, costOf(cards[i]))) - 1].push_back(cards[i]);
    for (int i = 0; i < COLUMNS && mStacks[mColumn].empty(); ++i)
        mColumn = (mColumn + 1) % COLUMNS;
    mRow = std::max(0, std::min(mRow, (int) mStacks[mColumn].size() - 1));
}

//Into the deck, or out of it
bool DraftView::moveCard()
{
    const int id = selected();
    if (!id)
        return false;
    vector<int>& deck = mDeck->cards;
    if (mPage == PAGE_DECK)
    {
        vector<int>::iterator it = std::find(deck.begin(), deck.end(), id);
        if (it != deck.end()) deck.erase(it);
    }
    else
        deck.push_back(id);
    sound("card_flip.wav");
    stack();
    mStill = 0;
    return true;
}

DraftView::Event DraftView::press(JButton key)
{
    const bool lands = mDeck && mPage == PAGE_LANDS;
    const int column = mColumn, row = mRow, landRow = mLandRow;
    switch (key)
    {
    case JGE_BTN_LEFT:
    case JGE_BTN_RIGHT:
        if (lands)
        {
            int& count = mDeck->lands[kShown[mLandRow]];
            const int before = count;
            count = std::max(0, std::min(30, count + (key == JGE_BTN_RIGHT ? 1 : -1)));
            MenuSound::moved(before, count, MenuSound::CHANGE);
            return CHANGED;
        }
        for (int i = 0; i < COLUMNS; ++i)
        {
            mColumn = (mColumn + (key == JGE_BTN_RIGHT ? 1 : COLUMNS - 1)) % COLUMNS;
            if (mStacks[mColumn].size())
                break;
        }
        mRow = std::max(0, std::min(mRow, (int) mStacks[mColumn].size() - 1));
        break;
    case JGE_BTN_UP:
    case JGE_BTN_DOWN:
        if (lands)
            mLandRow = (mLandRow + (key == JGE_BTN_DOWN ? 1 : 4)) % 5;
        else if (mStacks[mColumn].size())
            mRow = (mRow + (key == JGE_BTN_DOWN ? 1 : (int) mStacks[mColumn].size() - 1)) % (int) mStacks[mColumn].size();
        break;
    case JGE_BTN_SEC:
        MenuSound::play(MenuSound::BACK);
        return LEAVE;
    case JGE_BTN_CANCEL:
        if (!mDeck)
            return LEAVE;
        if (mDeck->size() < DraftDeck::SIZE)
        {
            MenuSound::play(MenuSound::DENIED);
            mNote = 3;
            return NOTHING;
        }
        MenuSound::play(MenuSound::CHOOSE);
        return READY;
    case JGE_BTN_NEXT:
    case JGE_BTN_PREV:
        if (!mDeck)
            return NOTHING;
        mPage = (mPage + (key == JGE_BTN_NEXT ? 1 : PAGE_COUNT - 1)) % PAGE_COUNT;
        MenuSound::play(MenuSound::TAB);
        mColumn = mRow = 0;
        stack();
        mStill = 0;
        return NOTHING;
    case JGE_BTN_PRI:
        if (!mDeck)
            return NOTHING;
        *mDeck = mBrain->build(*mPool);
        sound("card_flip.wav");
        stack();
        mStill = 0;
        return CHANGED;
    case JGE_BTN_OK:
        if (mDeck && !lands)
            return moveCard() ? CHANGED : NOTHING;
        return NOTHING;
    default:
        return NOTHING;
    }
    if (column != mColumn || row != mRow)
        mStill = 0;
    if (column != mColumn || row != mRow || landRow != mLandRow)
        MenuSound::play(MenuSound::MOVE);
    return NOTHING;
}

void DraftView::render(const string& right)
{
    static const char * const pages[] = { "Deck", "Left out", "Lands" };
    JRenderer * r = JRenderer::GetInstance();
    if (mDeck)
        MenuSheet::tabs(_("Your deck"), pages, PAGE_COUNT, mPage);
    else
        MenuSheet::title(_("My cards"), right);
    if (mDeck && mPage == PAGE_LANDS)
    {
        renderLands();
        return;
    }
    const float width = MTG_MINIIMAGE_WIDTH * kStackScale, height = MTG_MINIIMAGE_HEIGHT * kStackScale;
    bool any = false;
    for (int i = 0; i < COLUMNS; ++i)
    {
        const int count = (int) mStacks[i].size();
        const float x = kStackX + i * kStackStep, step = count > 1 ? std::min(22.0f, (200 - 12 - height) / (count - 1)) : 0;
        any = any || count;
        write(i < COLUMNS - 1 ? numbers("%i", i + 1) : "6+", x + width / 2, kGridY - 2, 0.9f, grey(150), JGETEXT_CENTER);
        for (int c = 0; c < count; ++c)
        {
            if (i == mColumn && c == mRow)
                continue;
            renderThumb(mStacks[i][c], x, kGridY + 12 + c * step, kStackScale, 255, false, isFoil(mStacks[i][c]));
        }
        if (i == mColumn && mRow < count) //the one under the cursor over all the others
        {
            const float y = kGridY + 12 + mRow * step;
            r->FillRect(x - 2, y - 2, width + 4, height + 4, gold());
            renderThumb(mStacks[i][mRow], x, y, kStackScale, 255, false, isFoil(mStacks[i][mRow]));
        }
    }
    if (!any)
        write(_("Nothing here"), kStackX + 124, 130, 1.1f, grey(), JGETEXT_CENTER);
    renderBig(selected(), kBigX, isFoil(selected()));
    if (!mDeck)
    {
        renderCounts((*mPool), -1);
        MenuSheet::Hints().back(_("Back"));
        return;
    }
    renderCounts(mDeck->cards, mDeck->landCount());
    MenuSheet::Hints hints;
    if (mNote > 0)
        write(_("A deck needs 40 cards. Add some, or more lands."), MenuSheet::kLeft, MenuSheet::kHintY, 1, gold());
    else
    {
        if (any)
            hints.add(JGE_BTN_OK, mPage == PAGE_DECK ? _("Take out") : _("Add"));
        hints.add(JGE_BTN_PRI, _("Auto-build")).add(JGE_BTN_CANCEL, _("Ready"));
    }
    hints.back(_("Leave"));
}

void DraftView::renderLands()
{
    MenuSheet::panel();
    MenuSheet::highlight(MenuSheet::rowY(mLandRow));
    int needs[6] = { 0, 0, 0, 0, 0, 0 };
    for (size_t i = 0; i < mDeck->cards.size(); ++i)
    {
        MTGCard * card = cardOf(mDeck->cards[i]);
        for (int color = 1; card && color < 6; ++color)
            if (card->data->hasColor(color)) ++needs[color];
    }
    static const char * const names[] = { "", "Forest", "Island", "Mountain", "Swamp", "Plains" };
    for (int i = 0; i < 5; ++i)
    {
        const int color = kShown[i];
        const float y = MenuSheet::rowY(i);
        icon(color, MenuSheet::kLeft + 22, y + 11, 0.5f);
        write(_(names[color]), MenuSheet::kLeft + 38, y + 4, 1.2f, MenuSheet::ink(i == mLandRow));
        write(numbers("%i", mDeck->lands[color]), MenuSheet::kLeft + MenuSheet::kListWidth - 16, y + 4, 1.2f, gold(), JGETEXT_RIGHT);
    }
    write(numbers("%i lands", mDeck->landCount()), MenuSheet::kLeft + 14, MenuSheet::rowY(6), 1.1f, grey());
    MenuSheet::infoPanel();
    float y = MenuSheet::info(_("Basic lands"), numbers("Deck: %i of 40 cards", mDeck->size()), _("They are free. About 17 lands in 40 cards is right for most decks. Give the colour with more cards more of them.")) + 8;
    for (int i = 0; i < 5; ++i)
        if (needs[kShown[i]])
        {
            icon(kShown[i], MenuSheet::kInfoX + 20, y + 7, 0.42f);
            write(numbers(needs[kShown[i]] == 1 ? "%i card" : "%i cards", needs[kShown[i]]), MenuSheet::kInfoX + 34, y, 1.1f, white());
            y += 17;
        }
    MenuSheet::Hints hints;
    if (mNote > 0)
        write(_("A deck needs 40 cards. Add some, or more lands."), MenuSheet::kLeft, MenuSheet::kHintY, 1, gold());
    else
        hints.add(JGE_BTN_LEFT, "").add(JGE_BTN_RIGHT, _("Change")).add(JGE_BTN_PRI, _("Auto-build")).add(JGE_BTN_CANCEL, _("Ready"));
    hints.back(_("Leave"));
}

