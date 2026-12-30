#include "PrecompiledHeader.h"
#include "TranslateKeys.h"

#include "DeckMenu.h"
#include "DeckBoxes.h"
#include "DeckMenuItem.h"
#include "DeckMetaData.h"
#include "DeckManager.h"
#include "InteractiveButton.h"
#include "SimpleMenu.h"
#include "MenuSheet.h"
#include "MenuSound.h"
#include "JTypes.h"
#include "GameApp.h"
#include "Translate.h"

#include <iomanip>

namespace DeckMenuConst
{
    const int DETAILED_INFO_THRESHOLD = 20;
    const int kDetailedInfoButtonId = 10000;
}

namespace
{
    const float kPictureHeight = 80; //of a box or a portrait, on the panel of a deck
}

//
//  For the additional info window, maximum characters per line is roughly 30 characters across.
//  TODO:        
//    *** Need to make this configurable in a file somewhere to allow for class reuse

DeckMenu::DeckMenu(int id, JGuiListener* listener, int fontId, const string _title, const int&, bool showDetailsOverride, bool chooseOpponent) :
JGuiController(JGE::GetInstance(), id, listener), fontId(fontId), mShowDetailsScreen( showDetailsOverride )
{

#ifndef TOUCH_ENABLED
    setBackId(kCancelMenuID, false); //written at the bottom, and not in the list
#endif
    mAlwaysShowDetailsButton = false;
    mSelectedDeck = NULL;
    mY = MenuSheet::kTop;
    mX = MenuSheet::kLeft;

    menuInitialized = false;
    mOrderButtonId = 0;
    mShowBoxes = false;
    mPersonalizeId = 0;

    mAutoTranslate = true;
    maxItems = MenuSheet::kRows;

    // we want to cap the deck titles to 15 characters to avoid overflowing deck names
    title = _(_title);
    displayTitle = title;
    mFont = WResourceManager::Instance()->GetWFont(fontId);

    startId = 0;
    timeOpen = 0;
    mClosed = false;
    isOpponent = chooseOpponent;

    mSelectionTargetY = selectionY = MenuSheet::rowY(0);

    
    dismissButton = NEW InteractiveButton(this, DeckMenuConst::kDetailedInfoButtonId, Fonts::MAIN_FONT, _("info"), 400, 235, JGE_BTN_CANCEL);
    JGuiController::Add(dismissButton, true);

}

void DeckMenu::setOrderButton(const string& hint, int buttonId)
{
    mOrderHint = hint;
    mOrderButtonId = buttonId;
}

void DeckMenu::showDeckBoxes(int personalizeId)
{
    DeckBoxes::load();
    mShowBoxes = true;
    mPersonalizeId = personalizeId;
}

bool DeckMenu::CheckUserInput(JButton key)
{
    if (key == JGE_BTN_PRI && mPersonalizeId && mSelectedDeck && mListener && timeOpen >= 1)
    {
        mListener->ButtonPressed(mId, mPersonalizeId);
        return true;
    }
    if (key == JGE_BTN_PRI && mOrderHint.size() && mListener && timeOpen >= 1)
    {
        mListener->ButtonPressed(mId, mOrderButtonId);
        return true;
    }
    if (key == JGE_BTN_SEC && (timeOpen < 0 || pressBack()))
        return true;
    if ((key == JGE_BTN_LEFT || key == JGE_BTN_RIGHT) && mCount > maxItems) //a page at once: these lists can have more than 150 entries
    {
        const int before = mCurr;
        pointAt(key == JGE_BTN_LEFT ? MAX(0, mCurr - maxItems) : MIN(mCount - 1, mCurr + maxItems));
        MenuSound::moved(before, mCurr);
        return true;
    }
    return JGuiController::CheckUserInput(key);
}

DeckMetaData * DeckMenu::getSelectedDeck()
{
    if (mSelectedDeck) return mSelectedDeck;

    return NULL;
}

void DeckMenu::enableDisplayDetailsOverride()
{
    mAlwaysShowDetailsButton = true;
}

bool DeckMenu::showDetailsScreen()
{
    DeckMetaData * currentMenuItem = getSelectedDeck();
    if (currentMenuItem)
    {
        if (mAlwaysShowDetailsButton) return true;
        if (mShowDetailsScreen && currentMenuItem->getVictories() > DeckMenuConst::DETAILED_INFO_THRESHOLD) return true;
    }

    return false;
}

void DeckMenu::initMenuItems()
{
    float sY = MenuSheet::rowY(0);
    for (int i = startId; i < mCount; ++i)
    {
        float y = MenuSheet::rowY(i);
        DeckMenuItem * currentMenuItem = static_cast<DeckMenuItem*> (mObjects[i]);
        currentMenuItem->Relocate(mX, y);
        if (currentMenuItem->hasFocus()) sY = y;
    }
    mSelectionTargetY = selectionY = sY;

#ifndef TOUCH_ENABLED
    dismissButton->setImage(ButtonHints::icon(JGE_BTN_CANCEL));
#endif
}

void DeckMenu::selectRandomDeck(bool isAi)
{
    DeckManager *deckManager = DeckManager::GetInstance();
    vector<DeckMetaData *> *deckList = isAi ? deckManager->getAIDeckOrderList() : deckManager->getPlayerDeckOrderList();
    int random = rand() % (int)deckList->size();
    selectDeck( random, isAi );
}

void DeckMenu::selectDeck(int deckId, bool isAi)
{
    DeckManager *deckManager = DeckManager::GetInstance();
    vector<DeckMetaData *> *deckList = isAi ? deckManager->getAIDeckOrderList() : deckManager->getPlayerDeckOrderList();
    mSelectedDeck = deckList->at(deckId);
}

void DeckMenu::pointAt(int entry)
{
    if (entry < 0 || entry >= mCount || entry == mCurr || mCurr >= (int) mObjects.size())
        return;
    mObjects[mCurr]->Leaving(JGE_BTN_DOWN);
    mCurr = entry;
    mObjects[mCurr]->Entering();
}

//The picture of the entry under the cursor: the portrait of an opponent, or the box of one of the player's decks.
//It is only loaded when the cursor rests a moment, so that going down a long list never waits for pictures
void DeckPanel::update(bool same, float dt)
{
    dt = MIN(dt, 0.05f);
    mRest = same ? mRest + dt : 0;
    mAge += dt;
    mArt.update(dt);
}

JQuadPtr DeckPanel::portrait(DeckMetaData * deck)
{
    if (deck != mDeck)
    {
        mDeck = deck;
        mFile = deck->getAvatarFilename();
        if (mFile.empty())
            mFile = "noavatar.jpg";
        else if (!WResourceManager::Instance()->RetrieveTexture(mFile, RETRIEVE_NORMAL, TEXTURE_SUB_AVATAR))
            mFile = "baka.jpg"; //this opponent has no picture of its own
    }
    return WResourceManager::Instance()->RetrieveTempQuad(mFile, TEXTURE_SUB_AVATAR);
}

bool DeckPanel::fetch(DeckMetaData * deck, bool boxes)
{
    if (deck && boxes && !deck->mIsAI)
    {
        if (!DeckBoxes::fetch(DeckBoxes::lookOf(deck), kPictureHeight, mArt))
            return false;
        mArt.update(1); //it was there before the player looked: it does not come in slowly
    }
    else if (deck)
        portrait(deck);
    mRest = mAge = 1;
    return true;
}

//The box of the player's own deck, the portrait of an opponent. It comes in once the cursor rests: moving through a list loads nothing
void DeckPanel::picture(DeckMetaData * deck, float x, float y, bool boxes)
{
    const bool box = boxes && !deck->mIsAI;
    const float width = box ? 62.5f : 56, height = kPictureHeight;
    JRenderer * renderer = JRenderer::GetInstance();
    JQuadPtr picture;
    if (mRest > 0.12f && box)
    {
        //the box first, and the art too if there is a small copy of it. Loading the whole card waits a little longer
        DeckBoxes::render(DeckBoxes::lookOf(deck), x, y, height, mArt, mRest > 0.4f);
        const float left = 1 - MIN(1.0f, mAge * 8);
        if (left > 0)
            renderer->FillRect(x, y, width, height, SCREEN_COLOR((int) (255 * left), 24, 24, 29));
        return;
    }
    if (mRest > 0.12f)
        picture = portrait(deck);

    if (!picture.get())
    {
        mAge = 0;
        renderer->FillRect(x, y, width, height, SCREEN_COLOR(255, 24, 24, 29));
        return;
    }
    const float left = 1 - MIN(1.0f, mAge * 8);
    picture->SetHFlip(false);
    renderer->RenderQuad(picture.get(), x, y, 0, width / picture->mWidth, height / picture->mHeight);
    if (left > 0)
        renderer->FillRect(x, y, width, height, SCREEN_COLOR((int) (255 * left), 24, 24, 29));
}

//The picture, the name, what the record is, the colours, and a text
void DeckPanel::render(DeckMetaData * deck, const string& name, const string& text, bool boxes)
{
    using namespace PanelLook;
    if (!deck->mStatsLoaded)
        deck->LoadStats();
    const float x = MenuSheet::kInfoX + 12, y = MenuSheet::kTop + 12;
    picture(deck, x, y, boxes);
    const float textX = x + 74, width = MenuSheet::kInfoWidth - 98;
    write(name, textX, y, 1.4f, gold(), JGETEXT_LEFT, width);
    float line = y + 23;
    if (deck->mIsAI)
    {
        write(_(deck->getDifficultyString()), textX, line, 1.05f, white(), JGETEXT_LEFT, width);
        line += 16;
    }
    char record[64];
    if (deck->getGamesPlayed())
        snprintf(record, sizeof(record), _("Won %i of %i").c_str(), deck->getVictories(), deck->getGamesPlayed());
    else
        snprintf(record, sizeof(record), "%s", _("Not played yet").c_str());
    write(record, textX, line, 1.05f, grey(), JGETEXT_LEFT, width);

    const string colours = deck->getColorIndex();
    float manaX = textX;
    if (colours.size() >= 6)
        for (int i = Constants::MTG_COLOR_ARTIFACT; i < Constants::MTG_COLOR_WASTE; ++i)
            if (colours[i] == '1')
            {
                JRenderer::GetInstance()->RenderQuad(manaIcons[i].get(), manaX + 7, line + 25, 0, 0.45f, 0.45f);
                manaX += 17;
            }
    JRenderer::GetInstance()->FillRect(x, y + 92, MenuSheet::kInfoWidth - 24, 1, SCREEN_COLOR(160, 92, 84, 66));
    paragraph(text, x, y + 101, MenuSheet::kInfoWidth - 24);
}

void DeckMenu::renderSheet()
{
    using namespace PanelLook;
    MenuSheet::background();
    char place[24] = "";
    if (mSubtitle.empty() && mCount > maxItems)
        snprintf(place, sizeof(place), "%i / %i", mCurr + 1, mCount);
    MenuSheet::title(title, mSubtitle.empty() ? string(place) : mSubtitle);

    MenuSheet::panel();
    MenuSheet::highlight(selectionY - MenuSheet::kRow * startId);
    for (int i = startId; i < startId + maxItems && i < mCount; ++i)
    {
        DeckMenuItem * item = static_cast<DeckMenuItem*> (mObjects[i]);
        DeckMetaData * deck = item->getMetaData();
        if (deck && !deck->mStatsLoaded)
            deck->LoadStats();
        MenuSheet::row(item->getText(), item->getY() - MenuSheet::kRow * startId, item->hasFocus(), deck && !deck->getGamesPlayed() ? _("new") : "");
    }
    MenuSheet::scrollbar(startId, mCount);

    MenuSheet::infoPanel();
    MenuSheet::Hints hints;
    if (mCurr < mCount)
    {
        DeckMenuItem * item = static_cast<DeckMenuItem*> (mObjects[mCurr]);
        mSelectedDeck = item->getMetaData();
        const string text = _(item->getDescription());
        if (mSelectedDeck)
        {
            mPanel.render(mSelectedDeck, item->getText(), text, mShowBoxes);
        }
        else
        {
            std::map<int, string>::const_iterator note = mNotes.find(item->GetId());
            renderMore(MenuSheet::info(item->getText(), note == mNotes.end() ? "" : _(note->second), text));
        }
        hints.add(JGE_BTN_OK, _("Choose"));
        if (showDetailsScreen())
            hints.add(JGE_BTN_CANCEL, _("Details"));
        if (mSelectedDeck && mPersonalizeId)
            hints.add(JGE_BTN_PRI, _("Personalize"));
    }
    if (mOrderHint.size())
        hints.add(JGE_BTN_PRI, _(mOrderHint));
    hints.back(_("Back"));
}

void DeckMenu::Render()
{
    if (!menuInitialized)
    {
        initMenuItems();
        timeOpen = 0;
        menuInitialized = true;
    }
    renderSheet();
}

void DeckMenu::Update(float dt)
{
    const int before = mCurr;
    const bool wasClosing = timeOpen < 0;
    JGuiController::Update(dt);
    mPanel.update(mCurr == before, dt);
    
    if (mCurr > startId + maxItems - 1)
        startId = mCurr - maxItems + 1;
    else if (mCurr < startId) 
        startId = mCurr;

    selectionY += (mSelectionTargetY - selectionY) * MIN(1.0f, 22 * dt);

    if (timeOpen < 0 && !wasClosing)
    {
        //closes from the next update on: see SimpleMenu::Update
    }
    else if (timeOpen < 0)
    {
        timeOpen += dt * 10;
        if (timeOpen >= 0)
        {
            timeOpen = 0;
            mClosed = true;
        }
    }
    else
    {
        mClosed = false;
        timeOpen += dt * 10;
    }
    
}

string DeckMenu::describe(const string& name, const string& desc, DeckMetaData * deck)
{
    const char * found = Translator::GetInstance()->deckValues.find(name);
    string result = found ? string(found) : deck ? deck->getDescription() : desc;
    if (deck && deck->isCommanderDeck())
        result += " (" + _("CMD") + ")"; // It will show a CMD suffix for Commander Decks.
    return result;
}

void DeckMenu::Add(int id, const string& text, const string& desc, bool forceFocus, DeckMetaData * deckMetaData)
{
    if (!mBackListed && id == mBackId)
        return;
    DeckMenuItem * menuItem = NEW DeckMenuItem(this, id, fontId, text, 0, 
            MenuSheet::rowY(mCount), (mCount == 0), mAutoTranslate, deckMetaData);
    menuItem->setDescription(describe(text, desc, deckMetaData));

    JGuiController::Add(menuItem);

    if (forceFocus)
    {
        mObjects[mCurr]->Leaving(JGE_BTN_DOWN);
        mCurr = mCount - 1;
        menuItem->Entering();
    }
}

bool DeckMenu::focusOnDeck(int deckId)
{
    for (int i = 0; i < mCount; ++i)
    {
        DeckMetaData * deck = static_cast<DeckMenuItem*> (mObjects[i])->getMetaData();
        if (deck && deck->getDeckId() == deckId)
            return focusOn(mObjects[i]->GetId());
    }
    return false;
}

void DeckMenu::Close()
{
    timeOpen = -1.0;
}

DeckMenu::~DeckMenu()
{
    dismissButton = NULL;
}
