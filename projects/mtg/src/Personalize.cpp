#include "PrecompiledHeader.h"
#include "MenuSound.h"

#include "Personalize.h"
#include "CardGui.h"
#include "GameApp.h"
#include "GameOptions.h"
#include "MTGCard.h"
#include "MTGDeck.h"
#include "MenuSheet.h"

#include <algorithm>

using namespace PanelLook;

namespace
{
    const int kColumns = 6, kRowsShown = 3;
    const float kValueLeft = MenuSheet::kLeft + 66, kValueRight = MenuSheet::kLeft + MenuSheet::kListWidth - 10;
    const float kGridX = 14, kGridY = 40, kStepX = 49, kStepY = 66.5f; //small cards
    const float kBigY = 140, kBigHeight = 200; //the card under the cursor
    const float kAsk = 0.12f; //a large picture is only loaded when the choice stays for so long

    //Loads one picture. False: it was there already, or there is none
    bool fetch(int id, bool thumb)
    {
        MTGCard * card = MTGCollection()->getCardById(id);
        WResourceManager * pictures = WResourceManager::Instance();
        if (!card || options[Options::DISABLECARDS].number)
            return false;
        if (pictures->IsThreaded())
        {
            pictures->RetrieveCard(card, thumb ? RETRIEVE_THUMB : RETRIEVE_NORMAL);
            return false;
        }
        if (pictures->RetrieveCard(card, RETRIEVE_EXISTING, thumb ? (int) TEXTURE_SUB_THUMB : CACHE_NORMAL).get() || pictures->RetrieveError() == CACHE_ERROR_404)
            return false;
        pictures->RetrieveCard(card, thumb ? RETRIEVE_THUMB : RETRIEVE_NORMAL);
        return true;
    }

    void renderThumb(int id, float x, float y, float scale)
    {
        MTGCard * card = MTGCollection()->getCardById(id);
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
        if (!quad.get())
            quad = known ? CardGui::AlternateThumbQuad(card) : pictures->GetQuad(kGenericCardThumbnailID);
        if (quad.get())
        {
            quad->SetColor(ARGB(255, 255, 255, 255));
            const float hotX = quad->mHotSpotX, hotY = quad->mHotSpotY;
            quad->SetHotSpot(quad->mWidth / 2, quad->mHeight / 2);
            r->RenderQuad(quad.get(), x + width / 2, y + height / 2, 0, width / quad->mWidth, height / quad->mHeight);
            quad->SetHotSpot(hotX, hotY);
        }
        else
            r->FillRect(x, y, width, height, SCREEN_COLOR(255, 40, 40, 46));
        if (known)
            write(_(card->data->name), x + 2, y + 2, 0.8f, white(), JGETEXT_LEFT, width - 4);
    }

    //The card under the cursor. Until its picture is there, the small one stands in for it
    void renderBig(int id, float x)
    {
        MTGCard * card = MTGCollection()->getCardById(id);
        if (!card)
            return;
        WResourceManager * pictures = WResourceManager::Instance();
        const bool words = options[Options::DISABLECARDS].number != 0;
        if (!words && !pictures->IsThreaded() && !pictures->RetrieveCard(card, RETRIEVE_EXISTING, CACHE_NORMAL).get() && pictures->RetrieveError() != CACHE_ERROR_404)
        {
            const float scale = kBigHeight / MTG_MINIIMAGE_HEIGHT;
            renderThumb(id, x - MTG_MINIIMAGE_WIDTH * scale / 2, kBigY - kBigHeight / 2, scale);
            return;
        }
        CardGui::DrawCard(card, Pos(x, kBigY, kBigHeight / 250, 0, 255), words ? DrawMode::kText : DrawMode::kNormal, false, true);
    }

    //The name inside the file of a deck, and nothing else of it: what was changed in the editor is saved there
    void renameDeck(const string& file, const string& name)
    {
        JFileSystem * files = JFileSystem::GetInstance();
        string contents;
        if (!files->readIntoString(file, contents))
            return; //a new deck that was not saved yet: its name is saved with it
        const string start = "#NAME:";
        size_t at = contents.compare(0, start.size(), start) ? contents.find("\n" + start) : 0;
        if (at == string::npos)
            contents = start + name + "\n" + contents;
        else
        {
            if (contents[at] == '\n') ++at;
            const size_t end = contents.find_first_of("\r\n", at);
            contents = contents.substr(0, at) + start + name + (end == string::npos ? string("\n") : contents.substr(end));
        }
        std::ofstream out;
        const string fresh = file + ".tmp";
        if (!files->openForWrite(out, fresh))
            return;
        out.write(contents.data(), contents.size());
        const bool good = out.good();
        out.close();
        if (!good)
            return;
        files->Remove(file);
        files->Rename(fresh, file);
    }
}

Personalize::Personalize(const string& name) :
    mName(name), mCard(0), mLine(NAME), mGrid(false), mClosed(false), mChanged(false), mCursor(0), mTop(0), mStill(0)
{
}

Personalize::~Personalize()
{
}

string Personalize::nameOfCard(int id)
{
    MTGCard * card = id ? MTGCollection()->getCardById(id) : NULL;
    return card && card->data ? _(card->data->getName()) : "";
}

void Personalize::save()
{
    if (mChanged)
        store();
    mChanged = false;
}

void Personalize::update(float dt)
{
    dt = std::min(dt, 0.05f);
    mArt.update(dt);
    if (options.keypadActive())
    {
        options.keypadUpdate(dt);
        if (mTyped != "")
        {
            const string typed = proper(options.keypadFinish());
            mTyped = "";
            if (typed.size() && typed != mName)
            {
                mName = typed;
                mChanged = true;
            }
        }
        return;
    }
    mStill += dt;
    JButton key;
    while (!mClosed && !options.keypadActive() && (key = JGE::GetInstance()->ReadButton()) != JGE_BTN_NONE)
    {
        if (mGrid)
            pressGrid(key);
        else
            press(key);
    }
    if (mClosed)
        return;
    //the small pictures: of the grid, or of the cards next to the chosen one, so that they are there when it changes
    if (mGrid)
    {
        const int end = std::min((int) mPictures.size(), (mTop + kRowsShown) * kColumns);
        for (int i = mTop * kColumns; i < end; ++i)
            if (fetch(mPictures[i], true))
                return;
        if (mStill > kAsk)
            fetch(mPictures[mCursor], false);
    }
    else if (showsPicture() && mPictures.size())
    {
        const int count = (int) mPictures.size();
        const int at = (int) (std::find(mPictures.begin(), mPictures.end(), shownCard()) - mPictures.begin());
        if (fetch(shownCard(), true) || mLine != PICTURE)
            return;
        for (int by = 1; by < 3; ++by)
            if (fetch(mPictures[(at + by) % count], true) || fetch(mPictures[(at + count * 2 - by) % count], true))
                return;
    }
}

void Personalize::press(JButton key)
{
    switch (key)
    {
    case JGE_BTN_UP:
    case JGE_BTN_DOWN:
        do
            mLine = (mLine + (key == JGE_BTN_DOWN ? 1 : LINES - 1)) % LINES;
        while (!has(mLine));
        MenuSound::play(MenuSound::MOVE);
        break;
    case JGE_BTN_LEFT:
    case JGE_BTN_RIGHT:
        if (mLine == NAME || !canUse(mLine))
            break;
        MenuSound::play(mLine == PICTURE ? MenuSound::CARD : MenuSound::CHANGE);
        if (mLine == PICTURE)
            stepPicture(key == JGE_BTN_RIGHT ? 1 : -1);
        else
            step(mLine, key == JGE_BTN_RIGHT ? 1 : -1);
        mChanged = true;
        mStill = 0;
        break;
    case JGE_BTN_OK:
        MenuSound::play(MenuSound::CHOOSE);
        if (mLine == NAME)
        {
            mTyped = "";
            options.keypadStart(mName, &mTyped);
            options.keypadTitle(_("Name"));
        }
        else if (mLine == PICTURE && canUse(PICTURE))
            openGrid();
        break;
    case JGE_BTN_CANCEL:
        MenuSound::play(MenuSound::CHANGE);
        mCard = 0;
        automatic();
        mChanged = true;
        mStill = 0;
        break;
    case JGE_BTN_SEC:
        MenuSound::play(MenuSound::BACK);
        save();
        mClosed = true;
        JGE::GetInstance()->ResetInput();
        break;
    default:
        break;
    }
}

void Personalize::stepPicture(int by)
{
    const int count = (int) mPictures.size();
    const vector<int>::iterator it = std::find(mPictures.begin(), mPictures.end(), shownCard());
    //a picture that was chosen stays when its card is gone: from there to the first or the last one
    const int at = it != mPictures.end() ? (int) (it - mPictures.begin()) : by > 0 ? -1 : count;
    mCard = mPictures[(at + by + count) % count];
}

void Personalize::openGrid()
{
    const vector<int>::iterator it = std::find(mPictures.begin(), mPictures.end(), shownCard());
    mCursor = it == mPictures.end() ? 0 : (int) (it - mPictures.begin());
    const int rows = ((int) mPictures.size() + kColumns - 1) / kColumns;
    mTop = std::max(0, std::min(mCursor / kColumns - 1, rows - kRowsShown));
    mGrid = true;
    mStill = 0;
}

void Personalize::pressGrid(JButton key)
{
    const int count = (int) mPictures.size(), before = mCursor;
    switch (key)
    {
    case JGE_BTN_LEFT: mCursor = std::max(0, mCursor - 1); break;
    case JGE_BTN_RIGHT: mCursor = std::min(count - 1, mCursor + 1); break;
    case JGE_BTN_UP: if (mCursor >= kColumns) mCursor -= kColumns; break;
    case JGE_BTN_DOWN: if (mCursor / kColumns < (count - 1) / kColumns) mCursor = std::min(count - 1, mCursor + kColumns); break;
    case JGE_BTN_PREV: mCursor = std::max(0, mCursor - kColumns * kRowsShown); break;
    case JGE_BTN_NEXT: mCursor = std::min(count - 1, mCursor + kColumns * kRowsShown); break;
    case JGE_BTN_OK:
        MenuSound::play(MenuSound::CHOOSE);
        mCard = mPictures[mCursor];
        mChanged = true;
        mGrid = false;
        break;
    case JGE_BTN_SEC:
        MenuSound::play(MenuSound::BACK);
        mGrid = false;
        break;
    default:
        break;
    }
    mTop = std::max(mCursor / kColumns - kRowsShown + 1, std::min(mTop, mCursor / kColumns));
    MenuSound::moved(before, mCursor);
    if (mCursor != before || !mGrid)
        mStill = 0;
}

void Personalize::renderGrid()
{
    JRenderer * r = JRenderer::GetInstance();
    const int count = (int) mPictures.size();
    MenuSheet::background();
    char place[32];
    snprintf(place, sizeof(place), "%i / %i", mCursor + 1, count);
    MenuSheet::title(_("Choose a picture"), place);
    for (int i = mTop * kColumns; i < std::min(count, (mTop + kRowsShown) * kColumns); ++i)
    {
        const float x = kGridX + (i % kColumns) * kStepX, y = kGridY + 1 + (i / kColumns - mTop) * kStepY;
        if (i == mCursor)
            r->FillRect(x - 2.5f, y - 2.5f, MTG_MINIIMAGE_WIDTH + 5, MTG_MINIIMAGE_HEIGHT + 5, gold());
        renderThumb(mPictures[i], x, y, 1);
    }
    const int rows = (count + kColumns - 1) / kColumns;
    if (rows > kRowsShown)
    {
        const float height = kStepY * kRowsShown - 6, part = std::max(10.f, height * kRowsShown / rows);
        r->FillRect(311, kGridY + 1, 2, height, SCREEN_COLOR(255, 70, 64, 50));
        r->FillRect(311, kGridY + 1 + (height - part) * mTop / (rows - kRowsShown), 2, part, gold());
    }
    renderBig(mPictures[mCursor], 394);
    MenuSheet::Hints().add(JGE_BTN_OK, _("Choose")).back(_("Back"));
}

void Personalize::render()
{
    if (mGrid)
    {
        renderGrid();
        return;
    }
    static const char * const names[] = { "Name", "Box", "Colour", "Picture" };
    JRenderer * r = JRenderer::GetInstance();
    MenuSheet::background();
    MenuSheet::title(_("Personalize"));
    MenuSheet::panel();
    int row = 0;
    for (int line = 0; line < LINES; ++line)
    {
        if (!has(line))
            continue;
        const float y = MenuSheet::rowY(row++);
        const bool selected = line == mLine, can = canUse(line);
        if (selected)
            MenuSheet::highlight(y);
        write(_(names[line]), MenuSheet::kLeft + 14, y + 5, 1, can ? grey() : grey(100), JGETEXT_LEFT, kValueLeft - MenuSheet::kLeft - 18);
        const bool arrows = selected && can && line != NAME;
        write(value(line), (kValueLeft + kValueRight) / 2, y + 4, 1.15f, can ? MenuSheet::ink(selected) : grey(100), JGETEXT_CENTER, kValueRight - kValueLeft - 22);
        for (int side = 0; arrows && side < 2; ++side)
        {
            const float x = side ? kValueRight : kValueLeft, in = side ? -5.f : 5.f, middle = y + 11;
            float px[3] = { x, x + in, x + in }, py[3] = { middle, middle - 4, middle + 4 };
            r->FillPolygon(px, py, 3, gold());
        }
    }
    const float y = MenuSheet::rowY(row) + 8;
    r->FillRect(MenuSheet::kLeft + 14, y, MenuSheet::kListWidth - 28, 1, SCREEN_COLOR(160, 92, 84, 66));
    paragraph(about(mLine), MenuSheet::kLeft + 14, y + 9, MenuSheet::kListWidth - 28);

    MenuSheet::infoPanel();
    renderPreview(mStill > kAsk);

    MenuSheet::Hints hints;
    if (mLine == NAME)
        hints.add(JGE_BTN_OK, _("Rename"));
    else if (mLine == PICTURE && canUse(PICTURE))
        hints.add(JGE_BTN_OK, _("All pictures"));
    hints.add(JGE_BTN_CANCEL, _("Automatic")).back(_("Done"));
    if (options.keypadActive())
        options.keypadRender();
}

// ---------------------------------------------------------------------------------------------- a deck

PersonalizeDeck::PersonalizeDeck(int deckId, const string& file, const string& name, const vector<int>& cards) :
    Personalize(name), mDeckId(deckId), mOwnColour(DeckBoxes::colourFor(cards)), mFile(file), mOldName(name)
{
    mPictures = DeckBoxes::pictures(cards);
    mLook = DeckBoxes::chosen(deckId);
    mCard = mLook.card;
}

bool PersonalizeDeck::canUse(int line) const
{
    if (line == COLOUR) return DeckBoxes::hasColour(box());
    if (line == PICTURE) return DeckBoxes::hasPicture(box()) && mPictures.size();
    return true;
}

string PersonalizeDeck::value(int line) const
{
    switch (line)
    {
    case BOX: return _(DeckBoxes::boxName(box()));
    case COLOUR: return _(DeckBoxes::colourName(colour()));
    case PICTURE:
    {
        const string card = nameOfCard(shownCard());
        return card.empty() ? _("None") : card;
    }
    }
    return mName;
}

string PersonalizeDeck::about(int line) const
{
    static const char * const boxes[] = { "Leather with stitches and a gold stud.", "A gold frame around the art of a card.",
        "A card stands in the front of the box.", "The art goes all around the box." };
    switch (line)
    {
    case BOX:
        return _(boxes[box()]);
    case COLOUR:
        if (!canUse(COLOUR)) return _("This box takes its colours from the picture.");
        return mLook.colour < 0 ? _("Automatic: the colour of the deck.") : _("Chosen by you.");
    case PICTURE:
        if (!DeckBoxes::hasPicture(box())) return _("The Leather box has no picture.");
        if (mCard) return _("Chosen by you. It stays, even if the card leaves the deck.");
        if (mPictures.empty()) return _("There are no cards in this deck yet.");
        return _("Automatic: the rarest creature, or the rarest card.");
    }
    return _("The name of the deck.");
}

void PersonalizeDeck::step(int line, int by)
{
    if (line == BOX)
        mLook.box = (box() + by + DeckBoxes::BOXES) % DeckBoxes::BOXES;
    else
        mLook.colour = (colour() + by + DeckBoxes::COLOURS) % DeckBoxes::COLOURS;
}

void PersonalizeDeck::automatic()
{
    mLook = DeckLook();
}

void PersonalizeDeck::renderPreview(bool ask)
{
    DeckLook look;
    look.box = box();
    look.colour = colour();
    look.card = shownCard();
    DeckBoxes::render(look, MenuSheet::kInfoX + (MenuSheet::kInfoWidth - 144) / 2 + 2, MenuSheet::kTop - 3, 184, mArt, ask, true);
}

void PersonalizeDeck::store()
{
    mLook.card = mCard;
    DeckBoxes::choose(mDeckId, mLook);
    if (mName != mOldName)
        renameDeck(mFile, mName);
    mOldName = mName;
}
