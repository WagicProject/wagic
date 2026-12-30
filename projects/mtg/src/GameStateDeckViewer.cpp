/*
 * GameStateDeckViewer.cpp
 * Class handling the Deck Editor
 */

#include "PrecompiledHeader.h"
#include "TranslateKeys.h"
#include "MenuSound.h"
#include "PanelLook.h"
#include "Learning.h"

#include <math.h>
#include <iomanip>

#include "GameStateDuel.h"
#include "GameStateDeckViewer.h"
#include "DeckBoxes.h"
#include "Personalize.h"
#include "DeckShare.h"
#include "Translate.h"
#include "ManaCostHybrid.h"
#include "MTGCardInstance.h"
#include "WFilter.h"
#include "WDataSrc.h"
#include "DeckManager.h"
#include "DeckMetaData.h"
#include "DeckEditorMenu.h"
#include "SimpleMenu.h"
#include "utils.h"
#include "AIPlayer.h"
#include "GameApp.h"
#include "CardTrade.h"

#include "CarouselDeckView.h"
#include "GridDeckView.h"
#include "DeckEditorGuide.h"

#define NO_USER_ACTIVITY_HELP_DELAY 10

static std::string kBgFile = "";

GameStateDeckViewer::GameStateDeckViewer(GameApp* parent) :
    GameState(parent, "deckeditor"), mView(NULL), mCurrentView(CAROUSEL_VIEW)
{
    bgMusic = NULL;
    isAIDeckSave = false;
    mSwitching = false;
    mPreloadStep = 0;
    welcome_menu = NULL;
    myCollection = NULL;
    myDeck = NULL;
    mySideboard = NULL;
    myCommandZone = NULL;
    myDungeonZone = NULL;
    filterMenu = NULL;
    source = NULL;
    hudAlpha = 0;
    subMenu = NULL;
    sbMenu = NULL;
    deckMenu = NULL;
    mStatsWrapper = NULL;
    mOwnStats = NULL;
    mPersonalize = NULL;
    mDressed = 0;
    
    statsPrevButton = NEW InteractiveButton(NULL, kPrevStatsButtonId, Fonts::MAIN_FONT, "Stats",  SCREEN_WIDTH_F - 35, SCREEN_HEIGHT_F - 20, JGE_BTN_PREV);
    toggleDeckButton = NEW InteractiveButton(NULL, kToggleDeckActionId, Fonts::MAIN_FONT, "View Deck", 10, SCREEN_HEIGHT_F - 20, JGE_BTN_PRI);
    sellCardButton = NEW InteractiveButton(NULL, kSellCardActionId, Fonts::MAIN_FONT, "Sell Card", (SCREEN_WIDTH_F/ 2) - 125, SCREEN_HEIGHT_F - 20, JGE_BTN_SEC);
    sb_cmd_dng_Button = NEW InteractiveButton(NULL, kSBActionId, Fonts::MAIN_FONT, "View SB", (SCREEN_WIDTH_F/ 2) - 35, SCREEN_HEIGHT_F - 20, JGE_BTN_CTRL);
    filterButton = NEW InteractiveButton(NULL, kFilterButtonId, Fonts::MAIN_FONT, "Filter", (SCREEN_WIDTH_F - 116), SCREEN_HEIGHT_F - 20, JGE_BTN_SOUND);
    menuButton = NEW InteractiveButton(NULL, kMenuButtonId, Fonts::MAIN_FONT, "Menu", (SCREEN_WIDTH_F - 76), SCREEN_HEIGHT_F - 20, JGE_BTN_MENU);
    //TODO: Check if that button is available:
    toggleViewButton = NEW InteractiveButton(NULL, kSwitchViewButton, Fonts::MAIN_FONT, "Grid", (SCREEN_WIDTH_F/ 2) + 50, SCREEN_HEIGHT_F - 20, JGE_BTN_MAX);
    toggleUpButton = NEW InteractiveButton(NULL, kToggleUpButton, Fonts::MAIN_FONT, "UP", 10, 25, JGE_BTN_DOWN);
    toggleDownButton = NEW InteractiveButton(NULL, kToggleDownButton, Fonts::MAIN_FONT, "DN", SCREEN_WIDTH_F-25, 25, JGE_BTN_UP);
    toggleLeftButton = NEW InteractiveButton(NULL, kToggleLeftButton, Fonts::MAIN_FONT, "<<", 10, SCREEN_HEIGHT_F/2, JGE_BTN_LEFT);
    toggleRightButton = NEW InteractiveButton(NULL, kToggleRightButton, Fonts::MAIN_FONT, ">>", SCREEN_WIDTH_F-20, SCREEN_HEIGHT_F/2, JGE_BTN_RIGHT);
}

GameStateDeckViewer::~GameStateDeckViewer()
{
    SAFE_DELETE(bgMusic);
    SAFE_DELETE(mOwnStats);
    SAFE_DELETE(toggleDeckButton);
    SAFE_DELETE(sellCardButton);
    SAFE_DELETE(sb_cmd_dng_Button);
    SAFE_DELETE(statsPrevButton);
    SAFE_DELETE(filterButton);
    SAFE_DELETE(toggleViewButton);
    SAFE_DELETE(mView);
    SAFE_DELETE(toggleUpButton);
    SAFE_DELETE(toggleDownButton);
    SAFE_DELETE(toggleLeftButton);
    SAFE_DELETE(toggleRightButton);
    
    if (myDeck)
    {
        SAFE_DELETE(myDeck->parent);
        SAFE_DELETE(myDeck);
    }
    if (mySideboard)
    {
        SAFE_DELETE(mySideboard->parent);
        SAFE_DELETE(mySideboard);
    }
    if (myCommandZone)
    {
        SAFE_DELETE(myCommandZone->parent);
        SAFE_DELETE(myCommandZone);
    }
    if (myDungeonZone)
    {
        SAFE_DELETE(myDungeonZone->parent);
        SAFE_DELETE(myDungeonZone);
    }
    if (myCollection)
    {
        SAFE_DELETE(myCollection->parent);
        SAFE_DELETE(myCollection);
    }
    SAFE_DELETE(filterMenu);
    kBgFile = ""; //Reset the chosen background.
}

void GameStateDeckViewer::rebuildFilters()
{
    if (!filterMenu) filterMenu = NEW WGuiFilters("Filter by...", NULL);
    if (source)
        SAFE_DELETE(source);
    source = NEW WSrcDeckViewer(myDeck, myCollection);
    filterMenu->setSrc(source);
    if (mView->deck() != myDeck) source->swapSrc();
    filterMenu->Finish(true);

    // no stats need updating if there isn't a deck to update
    if (mStatsWrapper && myDeck)
        mStatsWrapper->updateStats( myDeck );;
}

void GameStateDeckViewer::updateFilters()
{
    if (!mView->deck() || !filterMenu) return;

    filterMenu->recolorFilter(mView->filter() - 1);
    filterMenu->Finish(true);
    mStatsWrapper->updateStats( myDeck );;
    return;
}

void GameStateDeckViewer::toggleCollection()
{
    if(mView->deck() == mySideboard || mView->deck() == myCommandZone || mView->deck() == myDungeonZone)
        return;

    MenuSound::play(MenuSound::TAB);
    if (mView->deck() == myCollection)
    {
        toggleDeckButton->setText("Collection");
        mView->SetDeck(myDeck);
    }
    else
    {
        toggleDeckButton->setText("View Deck");
        mView->SetDeck(myCollection);
    }
    source->swapSrc();
    updateFilters();
}

void GameStateDeckViewer::toggleSB_CMD_DNG()
{
    if(mView->deck() == myDeck)
        return;

    MenuSound::play(MenuSound::TAB);
    if (mView->deck() == myCollection)
    {
        mView->SetDeck(mySideboard);
        sb_cmd_dng_Button->setText("View CMD");
    }
    else if (mView->deck() == mySideboard)
    {
        mView->SetDeck(myCommandZone);
        sb_cmd_dng_Button->setText("View DNG");
    }
    else if (mView->deck() == myCommandZone)
    {
        mView->SetDeck(myDungeonZone);
        sb_cmd_dng_Button->setText("View Coll.");
    }
    else
    {
        mView->SetDeck(myCollection);
        sb_cmd_dng_Button->setText("View SB");
    }
    //source->swapSrc();
    //updateFilters();
}

//after renaming and on the first start.
//reloadWelcomeMenu
void GameStateDeckViewer::updateDecks()
{
    SAFE_DELETE(welcome_menu);
    welcome_menu = NEW DeckEditorMenu(MENU_DECK_SELECTION, this, Fonts::OPTION_FONT, "Choose Deck To Edit");
    vector<DeckMetaData *> playerDeckList = fillDeckMenu(welcome_menu, options.profileFile(), "", NULL, 0, GAME_TYPE_CLASSIC, true); // Show all decks in deck editor menu...

    newDeckname = "";
    welcome_menu->Add(MENU_ITEM_NEW_DECK, "New Deck...", _("Start with an empty deck."));
    welcome_menu->Add(MENU_ITEM_IMPORT_DECK, "Import Deck...", _("Makes a deck from a list of cards, like \"4 Lightning Bolt\". Put the list in User/decks as a .txt file."));
    if (options[Options::CHEATMODE].number && (!myCollection || myCollection->getCount(WSrcDeck::UNFILTERED_MIN_COPIES) < 4))
    {
        welcome_menu->Add(MENU_ITEM_CHEAT_MODE, "Unlock cards");
    }
    welcome_menu->Add(MENU_ITEM_CANCEL, "Cancel");
    //What a deck looks like is chosen here, where decks are made
    welcome_menu->showDeckBoxes(MENU_ITEM_PERSONALIZE_LISTED);

    // update the deckmanager with the latest information
    DeckManager::GetInstance()->updateMetaDataList(&playerDeckList, false);
}

void GameStateDeckViewer::buildEditorMenu()
{
    SAFE_DELETE(deckMenu);

    deckMenu = NEW DeckEditorMenu(MENU_DECK_BUILDER, this, Fonts::OPTION_FONT, "Deck Editor", myDeck, mStatsWrapper);

    deckMenu->Add(MENU_ITEM_FILTER_BY, _("Filter By..."), _("Narrow down the list of cards. "));
    deckMenu->Add(MENU_ITEM_TOGGLE_VIEW, mCurrentView == CAROUSEL_VIEW ? _("Grid view") : _("Carousel view"),
                  mCurrentView == CAROUSEL_VIEW ? _("Browse two rows of cards.") : _("Browse one large card at a time."));
    deckMenu->Add(MENU_ITEM_SWITCH_DECKS_NO_SAVE, _("Switch Decks"), _("Choose another deck."));
    deckMenu->Add(MENU_ITEM_PERSONALIZE, _("Personalize"), _("The name of the deck, its box, the colour and the picture on it."));
    deckMenu->Add(MENU_ITEM_SHARE_DECK, _("Export Deck"), _("Writes the deck as a list of cards in User/decks, for a friend, another device or a deck site."));
    deckMenu->Add(MENU_ITEM_SAVE_RETURN_MAIN_MENU, _("Save & Quit Editor"), _("Save changes. Return to the main menu"));
    deckMenu->Add(MENU_ITEM_SAVE_AS_AI_DECK, _("Save As AI Deck"), _("All changes are final."));
    if (myDeck && myDeck->parent && fileExists(myDeck->parent->getFilename().c_str()))
        deckMenu->Add(MENU_ITEM_DELETE_DECK, _("Delete Deck"), _("Remove this deck for good. The cards stay in your collection."));
    deckMenu->Add(MENU_ITEM_MAIN_MENU, _("Quit Editor"), _("Return to the main menu."));
    deckMenu->Add(MENU_ITEM_EDITOR_CANCEL, _("Cancel"), _("Close menu."));
}

int GameStateDeckViewer::deckSize() const
{
    return myDeck->getCount(WSrcDeck::UNFILTERED_COPIES);
}

//What a new player hears here, once: one card goes in, another one out
void GameStateDeckViewer::teach()
{
    enum { WHY, SWAP, THANKS };
    const bool changed = Learning::has(Learning::DECK_CHANGED);
    if (!Learning::leads() || subMenu || sbMenu || (changed && mTaught != THANKS))
        mTip.say(NULL);
    else if (mTaught == THANKS)
        mTip.say("Well done! In your next duel, your new card is in your first hand.", true);
    else if (mStage == STAGE_WELCOME)
        mTip.say("Choose your deck with {ok}.");
    else if (mStage != STAGE_WAITING || (mView->deck() != myDeck && mView->deck() != myCollection))
        mTip.say(NULL);
    else if (mTaught == WHY)
        mTip.say("A good deck has 60 cards, and about 24 of them are lands. Yours has that.", true);
    else if (!mPutIn)
        mTip.say(mView->deck() == myDeck ? "This is your deck. {pri} shows the cards you can put in."
            : options.newCard && mView->getActiveCard() && mView->getActiveCard()->getMTGId() == options.newCard ? "This is your new card. Add it to your deck with {ok}."
            : "Choose a card in the colour of your deck, and add it with {ok}.");
    else if (deckSize() > mDeckSize)
        mTip.say(mView->deck() == myDeck ? "Now remove one card with {ok}, but not a land." : "One card too many now. {pri} shows your deck.");
    else
        mTip.say("60 cards again! {back} leaves the deck: save your changes.");
}

void GameStateDeckViewer::Start()
{
    mTaught = mPutIn = mDeckSize = 0;
    hudAlpha = 0;
#ifdef PSP
    mCardChanges.clear();
    mExploring = false;
    mGuideOpen = 1;
    mPendingSales = false;
    mLeaveToHome = false;
#endif
    mSwitching = false;
    subMenu = NULL;
    sbMenu = NULL;
    myDeck = NULL;
    mySideboard = NULL;
    myCommandZone = NULL;
    myDungeonZone = NULL;
    mStage = STAGE_WELCOME;

    last_user_activity = NO_USER_ACTIVITY_HELP_DELAY + 1;
    onScreenTransition = 0;

    pricelist = NEW PriceList("settings/prices.dat", MTGCollection());
    playerdata = NEW PlayerData(MTGCollection());
    myCollection = NEW DeckDataWrapper(playerdata->collection);
    myCollection->Sort(WSrcCards::SORT_ALPHA);
    setupView(mCurrentView, myCollection);
    toggleDeckButton->setText("View Deck");

    //Icons
    mIcons = manaIcons;
    for (int i = 0; i < Constants::NB_Colors; i++)
    {
        mIcons[i]->SetHotSpot(16, 16);
    }

#ifndef PSP
    // The legacy desktop editor uses a fixed controller diagram.
    pspIconsTexture = WResourceManager::Instance()->RetrieveTexture("iconspsp.png", RETRIEVE_MANAGE);

    char buf[512];
    for (int i = 0; i < 8; i++)
    {
        sprintf(buf, "iconspsp%d", i);
        pspIcons[i] = WResourceManager::Instance()->RetrieveQuad("iconspsp.png", (float) i * 32, 0, 32, 32, buf);
        pspIcons[i]->SetHotSpot(16, 16);
    }
#ifndef TOUCH_ENABLED
    toggleDeckButton->setImage(ButtonHints::icon(JGE_BTN_PRI));
    sellCardButton->setImage(ButtonHints::icon(JGE_BTN_SEC));
#endif
#endif
    
    //init welcome menu
    updateDecks();

    GameApp::playMusic("Track1.mp3");

    mEngine->ResetInput();
    JRenderer::GetInstance()->EnableVSync(true);
}

//The pictures of the list of decks, the first thing the editor shows: one per frame of the fade that leads here
bool GameStateDeckViewer::preloadStep()
{
#if defined (PSP)
    static const char * const kPictures[] = { "new.png" };
    const int count = (int) (sizeof(kPictures) / sizeof(kPictures[0]));
    if (mPreloadStep < count)
        WResourceManager::Instance()->RetrieveTempQuad(kPictures[mPreloadStep]);
    else if (mPreloadStep == count)
        BuildDeckList(options.profileFile(), "", NULL, 0, GAME_TYPE_CLASSIC, true); //the decks' files are read once, then remembered
    ++mPreloadStep;
    return mPreloadStep <= count;
#else
    return false; //there the pictures are picked at random among several
#endif
}

void GameStateDeckViewer::End()
{
    mPreloadStep = 0;
    JRenderer::GetInstance()->EnableVSync(false);

    if (mPersonalize)
        mPersonalize->save();
    SAFE_DELETE(mPersonalize);
    SAFE_DELETE(welcome_menu);
    SAFE_DELETE(deckMenu);
    SAFE_DELETE(subMenu);
    SAFE_DELETE(sbMenu);

#ifndef PSP
    WResourceManager::Instance()->Release(pspIconsTexture);
#endif
    if (myCollection)
    {
        SAFE_DELETE(myCollection);
    }
    if (myDeck)
    {
        SAFE_DELETE(myDeck->parent);
        SAFE_DELETE(myDeck);
    }
    if (mySideboard)
    {
        SAFE_DELETE(mySideboard->parent);
        SAFE_DELETE(mySideboard);
    }
    if (myCommandZone)
    {
        SAFE_DELETE(myCommandZone->parent);
        SAFE_DELETE(myCommandZone);
    }
    if (myDungeonZone)
    {
        SAFE_DELETE(myDungeonZone->parent);
        SAFE_DELETE(myDungeonZone);
    }
    SAFE_DELETE(pricelist);
    SAFE_DELETE(playerdata);
    SAFE_DELETE(filterMenu);
    SAFE_DELETE(source);
    kBgFile = ""; //Reset the chosen background.
}

void GameStateDeckViewer::addRemove(MTGCard * card)
{
    if (!card) return;
    if ((card->getRarity() == Constants::RARITY_T) || (card->getId() < 1)) return;
    if (mView->deck()->Remove(card, 1, (mView->deck() == myDeck)))
    {
        if (mView->deck() == myCollection)
        {
            if (!mPutIn)
                mDeckSize = deckSize();
            mPutIn = card->getMTGId();
        }
        else if (mPutIn == card->getMTGId())
            mPutIn = 0;
#ifdef PSP
        recordChange(SBMENU_ADD_NORMAL, card);
        if (mView->deck() == myCollection)
            mManaTip = !mTip.isShown() && Learning::first(Learning::MANA);
#endif
        if (mView->deck() == myCollection)
        {
            myDeck->Add(card);
            myDeck->Sort(WSrcCards::SORT_ALPHA);
        }
        else
        {
            myCollection->Add(card);
        }
    }
    myCollection->validate();
    myDeck->validate();
    mStatsWrapper->needUpdate = true;
    mView->reloadIndexes();
}

void GameStateDeckViewer::SBaddRemove(MTGCard * card)
{
    if (!card) return;
    if ((card->getRarity() == Constants::RARITY_T) || (card->getId() < 1)) return;
    if (mView->deck()->Remove(card, 1, (mView->deck() == mySideboard)))
    {
#ifdef PSP
        recordChange(SBMENU_ADD_SB, card);
#endif
        if (mView->deck() == myCollection)
        {
            mySideboard->Add(card);
            mySideboard->Sort(WSrcCards::SORT_ALPHA);
        }
        else
        {
            myCollection->Add(card);
        }
    }
    myCollection->validate();
    mySideboard->validate();
    mStatsWrapper->needUpdate = true;
    mView->reloadIndexes();
}

void GameStateDeckViewer::CMDaddRemove(MTGCard * card)
{
    if (!card) return;
    if ((card->getRarity() == Constants::RARITY_T) || (card->getId() < 1)) return;
    if (mView->deck()->Remove(card, 1, (mView->deck() == myCommandZone)))
    {
#ifdef PSP
        recordChange(SBMENU_ADD_CMD, card);
#endif
        if (mView->deck() == myCollection)
        {
            myCommandZone->Add(card);
            myCommandZone->Sort(WSrcCards::SORT_ALPHA);
        }
        else
        {
            myCollection->Add(card);
        }
    }
    myCollection->validate();
    myCommandZone->validate();
    mStatsWrapper->needUpdate = true;
    mView->reloadIndexes();
}

void GameStateDeckViewer::DNGaddRemove(MTGCard * card)
{
    if (!card) return;
    if ((card->getRarity() != Constants::RARITY_T) || (card->getId() < 1)) return;
    if (mView->deck()->Remove(card, 1, (mView->deck() == myDungeonZone)))
    {
#ifdef PSP
        recordChange(SBMENU_ADD_DNG, card);
#endif
        if (mView->deck() == myCollection)
        {
            myDungeonZone->Add(card);
            myDungeonZone->Sort(WSrcCards::SORT_ALPHA);
        }
        else
        {
            myCollection->Add(card);
        }
    }
    myCollection->validate();
    myDungeonZone->validate();
    mStatsWrapper->needUpdate = true;
    mView->reloadIndexes();
}

void GameStateDeckViewer::choiceAddRemove(MTGCard * card)
{
    if (!card) return;
    if ((card->getRarity() == Constants::RARITY_T) || (card->getId() < 1)) return;
    last_user_activity = 0;
    MenuSound::play(MenuSound::CHOOSE);
    const float menuXOffset = SCREEN_WIDTH_F - 300;
    const float menuYOffset = SCREEN_HEIGHT_F / 2;
    SAFE_DELETE(sbMenu);
    sbMenu = NEW SimpleMenu(JGE::GetInstance(), WResourceManager::Instance(), SBMENU_CHOICE, this,
                            Fonts::MAIN_FONT, menuXOffset, menuYOffset, _("Card actions").c_str());
    if (mView->deck() == myCollection)
    {
        if (!card->data->hasType("Dungeon"))
        {
            sbMenu->Add(SBMENU_ADD_NORMAL, _("Add to deck"));
            sbMenu->Add(SBMENU_ADD_SB, _("Add to sideboard"));
            if (card->data->hasType("Legendary") && (card->data->hasType("Creature") ||
                card->data->basicAbilities[Constants::CANBECOMMANDER] || card->data->hasType("Background")))
                sbMenu->Add(SBMENU_ADD_CMD, _("Choose as Commander"));
        }
        else
            sbMenu->Add(SBMENU_ADD_DNG, _("Add to Dungeons"));
#ifdef PSP
        if (myCollection->count(card) > 0)
            sbMenu->Add(SBMENU_SELL, _("Sell a copy"));
#endif
    }
    else if (mView->deck() == myCommandZone)
        sbMenu->Add(SBMENU_ADD_CMD, _("Remove as Commander"));
    else if (mView->deck() == mySideboard)
        sbMenu->Add(SBMENU_ADD_SB, _("Remove from sideboard"));
    else if (mView->deck() == myDungeonZone)
        sbMenu->Add(SBMENU_ADD_DNG, _("Remove from Dungeons"));
    else
        sbMenu->Add(SBMENU_ADD_NORMAL, _("Remove from deck"));
    sbMenu->setBackId(SBMENU_ADD_CANCEL);
    sbMenu->Add(SBMENU_ADD_CANCEL, _("Cancel"));
    mStatsWrapper->needUpdate = true;
}

void GameStateDeckViewer::insertSideBoard()
{
    if (!mySideboard->getCount())
        myDeck->parent->Sideboard.clear();
    else
    {
        vector<string> newSB;
        for (int i = 0; i < mySideboard->Size(true); i++)
        {
            MTGCard * current = mySideboard->getCard(i, true);
            int howmanyinDeck = mySideboard->count(current);
            for (int i = 0; i < howmanyinDeck; i++)
            {
                stringstream cid;
                cid << current->getMTGId();
                newSB.push_back(cid.str());
            }
        }
        myDeck->parent->replaceSB(newSB);
    }
}

void GameStateDeckViewer::insertCommandZone()
{
    if (!myCommandZone->getCount())
        myDeck->parent->CommandZone.clear();
    else
    {
        vector<string> newCMD;
        for (int i = 0; i < myCommandZone->Size(true); i++)
        {
            MTGCard * current = myCommandZone->getCard(i, true);
            int howmanyinDeck = myCommandZone->count(current);
            for (int i = 0; i < howmanyinDeck; i++)
            {
                stringstream cid;
                cid << current->getMTGId();
                newCMD.push_back(cid.str());
            }
        }
        myDeck->parent->replaceCMD(newCMD);
    }
}

void GameStateDeckViewer::insertDungeonZone()
{
    if (!myDungeonZone->getCount())
        myDeck->parent->DungeonZone.clear();
    else
    {
        vector<string> newDNG;
        for (int i = 0; i < myDungeonZone->Size(true); i++)
        {
            MTGCard * current = myDungeonZone->getCard(i, true);
            int howmanyinDeck = myDungeonZone->count(current);
            for (int i = 0; i < howmanyinDeck; i++)
            {
                stringstream cid;
                cid << current->getMTGId();
                newDNG.push_back(cid.str());
            }
        }
        myDeck->parent->replaceDNG(newDNG);
    }
}

void GameStateDeckViewer::saveDeck()
{
    //update the corresponding meta data object
    DeckMetaData *metaData = DeckManager::GetInstance()->getDeckMetaDataById( myDeck->parent->meta_id, false );
#ifdef PSP
    if (metaData && mOriginalName != myDeck->parent->meta_name)
        metaData->setDeckName(myDeck->parent->meta_name);
    mOriginalName = myDeck->parent->meta_name;
#else
    if (metaData && !newDeckname.empty())
        metaData->setDeckName(newDeckname);
#endif
    mSwitching = true;
    //insert sideboards to mydeck parents
    insertSideBoard();
    //insert commanders to mydeck parents
    insertCommandZone();
    //insert dungeons to mydeck parents
    insertDungeonZone();
    //save deck
    myDeck->save();
    if (Learning::leads() && mPutIn && !Learning::has(Learning::DECK_CHANGED))
    {
        Learning::remember(options.seenTips | (1 << Learning::DECK_CHANGED), mPutIn);
        mTaught = 2;
    }
    playerdata->save();
    pricelist->save();
#ifdef PSP
    GameApp::mycredits = playerdata->credits;
    mPendingSales = false;
    mCardChanges.clear();
#endif
}

/**
 Removes the deck being edited: its file and what was counted of its duels. Decks are found by counting deck1, deck2... until
 one is missing, so the ones after it move down a number. The cards are not touched: they belong to the collection.
 */
void GameStateDeckViewer::deleteDeck()
{
    if (!myDeck || !myDeck->parent || myDeck->parent->meta_id < 1)
        return;
    const int id = myDeck->parent->meta_id;
    const string folder = options.profileFile("", "", false);
    JFileSystem * files = JFileSystem::GetInstance();
    DeckManager * manager = DeckManager::GetInstance();
    char deck[512], next[512];

    //the figures on the screen may be among the ones the deck manager is about to forget
    if (!mOwnStats)
        mOwnStats = NEW StatsWrapper(0);
    mStatsWrapper = mOwnStats;

    sprintf(deck, "%s/deck%i.txt", folder.c_str(), id);
    if (!fileExists(deck))
        return;
    for (int i = id;; ++i)
    {
        sprintf(deck, "%s/deck%i.txt", folder.c_str(), i);
        sprintf(next, "%s/deck%i.txt", folder.c_str(), i + 1);
        manager->DeleteMetaData(deck, false);
        bool last = !fileExists(next);
        if (last) files->Remove(deck); else files->Rename(next, deck);
        //their duels won and lost, as the player sees them and as the opponents remember them
        sprintf(deck, "%s/stats/player_deck%i.txt", folder.c_str(), i);
        sprintf(next, "%s/stats/player_deck%i.txt", folder.c_str(), i + 1);
        files->Remove(deck);
        if (!last && fileExists(next)) files->Rename(next, deck);
        sprintf(deck, "ai/baka/stats/player_deck%i.stats", i);
        sprintf(next, "ai/baka/stats/player_deck%i.stats", i + 1);
        files->Remove(deck);
        if (!last && fileExists(next)) files->Rename(next, deck);
        if (last)
            break;
    }
    DeckStats::EndInstance();
    DeckBoxes::forget(id, true);
    DeckManager::ForgetPlayerDeck(id);

    // The deleted deck's unsaved changes must not follow the next deck.
#ifdef PSP
    mLeaveToHome = false;
    finishLeave(false);
#else
    updateDecks();
    mStage = STAGE_WELCOME;
    mSwitching = false;
#endif
}

//The lists of cards in User/decks, to make a deck of one
void GameStateDeckViewer::importMenu()
{
    mLists = DeckShare::lists();
    SAFE_DELETE(subMenu);
    const string title = mLists.empty() ? _("No lists in") + " " + DeckShare::folder() : _("Import Deck");
    subMenu = NEW SimpleMenu(mEngine, WResourceManager::Instance(), MENU_DECK_IMPORT, this, Fonts::MAIN_FONT, 0, 0, title.c_str());
    for (size_t i = 0; i < mLists.size(); ++i)
        subMenu->Add((int) i, mLists[i].c_str());
    if (mLists.empty())
        subMenu->Add(kCancelMenuID - 1, _("OK").c_str());
    subMenu->Add(kCancelMenuID, _("Cancel").c_str());
}

void GameStateDeckViewer::importDeck(int list)
{
    const DeckShare::Result result = DeckShare::read(mLists[list], playerdata->collection);
    mImported = result.deckId;
    if (mImported)
    {
        DeckBoxes::forget(mImported, false); //what was chosen for an older deck with this number
        ostringstream file; //a deck with this number may have been there before
        file << options.profileFile() << "/deck" << mImported << ".txt";
        DeckManager::GetInstance()->DeleteMetaData(file.str(), false);
        const bool switching = mSwitching;
        updateDecks();
        mSwitching = switching;
        vector<DeckMetaData *> * decks = DeckManager::GetInstance()->getPlayerDeckOrderList();
        for (size_t i = 0; i < decks->size(); ++i)
            if (decks->at(i) && decks->at(i)->getDeckId() == mImported)
                welcome_menu->pointAt((int) i); //what is missing is written beside it
    }
    ostringstream title;
    if (result.wanted)
        title << result.found << " " << _("of") << " " << result.wanted << " " << _("cards found");
    else
        title << _("This is not a list of cards");
    //The menu with the lists called this and is still in its Update: that is where it is deleted
    subMenu = NEW SimpleMenu(mEngine, WResourceManager::Instance(), MENU_DECK_IMPORTED, this, Fonts::MAIN_FONT, 0, 0, title.str().c_str());
    if (mImported)
        subMenu->Add(MENU_ITEM_YES, _("Look at the deck").c_str());
    subMenu->Add(MENU_ITEM_NO, _(mImported ? "Later" : "OK").c_str());
    subMenu->Add(kCancelMenuID, _("Cancel").c_str());
    mEngine->ResetInput();
}

void GameStateDeckViewer::shareDeck()
{
    if (!myDeck || !myDeck->parent) return;
    string file;
    const bool ok = DeckShare::write(myDeck->parent->meta_name, myDeck, mySideboard, myCommandZone, file);
    SAFE_DELETE(subMenu);
    subMenu = NEW SimpleMenu(mEngine, WResourceManager::Instance(), MENU_DECK_SHARED, this, Fonts::MAIN_FONT, 0, 0,
        (ok ? _("Saved in") + " " + DeckShare::folder() : _("The deck could not be written")).c_str());
    subMenu->Add(MENU_ITEM_NO, (ok ? file : _("OK")).c_str());
    subMenu->Add(kCancelMenuID, _("Cancel").c_str());
    mEngine->ResetInput();
}

/**
 save the deck in a readable format to allow people to edit the file offline
 */
void GameStateDeckViewer::saveAsAIDeck(string deckName)
{

    int deckId = AIPlayer::getTotalAIDecks() + 1;

    std::ostringstream oss;
    oss << "deck" <<deckId;
    string aiDeckName = oss.str();
    oss.str("");
    if (myDeck->parent->meta_desc == "")
        oss << endl << "Can you beat your own creations?" << endl << "User created AI Deck # " << deckId;
    else
        oss << myDeck->parent->meta_desc;
    string deckDesc = oss.str();
    string filepath = "ai/baka/";
    filepath.append(aiDeckName).append(".txt");
    DebugTrace("saving AI deck " << filepath);
    myDeck->save(filepath, true, deckName, deckDesc);
    AIPlayer::invalidateTotalAIDecks(); //We added one AI deck, so we need to invalidate the count cache
}

#ifdef PSP
void GameStateDeckViewer::recordChange(int zone, MTGCard *card)
{
    MenuSound::play(mView->deck() == myCollection ? MenuSound::ADD : MenuSound::REMOVE);
    const pair<int, int> key(zone, card->getMTGId());
    mCardChanges[key] += mView->deck() == myCollection ? 1 : -1;
    if (!mCardChanges[key]) mCardChanges.erase(key);
}

void GameStateDeckViewer::requestLeave(bool home)
{
    MenuSound::play(MenuSound::BACK);
    mLeaveToHome = home;
    mStage = STAGE_WAITING;
    mEngine->ResetInput();
    if (mCardChanges.empty() && !mPendingSales && mOriginalName == myDeck->parent->meta_name)
    {
        finishLeave(false);
        return;
    }
    subMenu = NEW SimpleMenu(mEngine, WResourceManager::Instance(), MENU_LEAVE_EDITOR, this,
                             Fonts::MAIN_FONT, 0, 0, _("Save changes?").c_str());
    subMenu->Add(MENU_ITEM_YES, _("Save changes"));
    subMenu->Add(MENU_ITEM_EDITOR_CANCEL, _("Keep editing"));
    subMenu->Add(MENU_ITEM_NO, _("Discard changes"));
}

void GameStateDeckViewer::finishLeave(bool save)
{
    if (save)
        saveDeck();
    if (mLeaveToHome)
    {
        mParent->DoTransition(TRANSITION_FADE, GAME_STATE_MENU);
        return;
    }
    // The wrapper shows only available copies. Reload the profile on discard
    // so a later deck save cannot commit a cancelled sale.
    if (!save && mPendingSales)
    {
        SAFE_DELETE(filterMenu);
        SAFE_DELETE(myCollection);
        SAFE_DELETE(playerdata);
        SAFE_DELETE(pricelist);
        playerdata = NEW PlayerData(MTGCollection());
        pricelist = NEW PriceList("settings/prices.dat", MTGCollection());
        myCollection = NEW DeckDataWrapper(playerdata->collection);
        myCollection->Sort(WSrcCards::SORT_ALPHA);
        mView->setCollection(playerdata->collection);
        mView->SetDeck(myCollection);
        rebuildFilters();
    }
    mPendingSales = false;
    mCardChanges.clear();
    mSwitching = false;
    updateDecks();
    mStage = STAGE_WELCOME;
}
#endif

void GameStateDeckViewer::sellCard()
{
    last_user_activity = 0;
    SAFE_DELETE(subMenu);
    char buffer[4096];
    {
        MTGCard * card = mView->getActiveCard();
        if (card && mView->deck()->count(card))
        {
            if (playerdata->collection->cards[card->getMTGId()] <= CardTrade::promised(card->getMTGId()))
            {
                subMenu = NEW SimpleMenu(JGE::GetInstance(), WResourceManager::Instance(), MENU_CARD_PURCHASE, this, Fonts::MAIN_FONT, SCREEN_WIDTH_F - 300, SCREEN_HEIGHT_F / 2,
                    _("Promised in a trade that is not finished").c_str());
                subMenu->setBackId(MENU_ITEM_NO);
                subMenu->Add(MENU_ITEM_NO, _("Cancel"));
                return;
            }
            int price = pricelist->getSellPrice(card);
#ifdef PSP
            snprintf(buffer, sizeof(buffer), "%s", _(card->data->getName()).c_str());
#else
            sprintf(buffer, "%s : $%i", _(card->data->getName()).c_str(), price);
#endif
            const float menuXOffset = SCREEN_WIDTH_F - 300;
            const float menuYOffset = SCREEN_HEIGHT_F / 2;
            subMenu = NEW SimpleMenu(JGE::GetInstance(), WResourceManager::Instance(), MENU_CARD_PURCHASE, this, Fonts::MAIN_FONT, menuXOffset, menuYOffset, buffer);
#ifdef PSP
            int remaining = playerdata->collection->cards[card->getMTGId()] - 1;
            snprintf(buffer, sizeof(buffer), _("Sell one for $%i  (%i left)").c_str(), price, remaining);
            subMenu->setBackId(MENU_ITEM_NO);
            subMenu->Add(MENU_ITEM_NO, _("Cancel"));
            subMenu->Add(MENU_ITEM_YES, buffer);
#else
            subMenu->Add(MENU_ITEM_YES, "Yes");
            subMenu->Add(MENU_ITEM_NO, "No", "", true);
            subMenu->setBackId(MENU_ITEM_NO);
#endif
        }
    }
    mStatsWrapper->needUpdate = true;
}

bool GameStateDeckViewer::userPressedButton()
{
    return ((toggleDeckButton->ButtonPressed())
            || (sellCardButton->ButtonPressed())
            || (sb_cmd_dng_Button->ButtonPressed())
            || (statsPrevButton->ButtonPressed())
            || (filterButton->ButtonPressed())
            || (menuButton->ButtonPressed())
            || (toggleViewButton->ButtonPressed())
            || (toggleUpButton->ButtonPressed())
            || (toggleDownButton->ButtonPressed())
            || (toggleLeftButton->ButtonPressed())
            || (toggleRightButton->ButtonPressed())
            );
}

void GameStateDeckViewer::setButtonState(bool state)
{
    toggleDeckButton->setIsSelectionValid(state);
    sellCardButton->setIsSelectionValid(state);
    sb_cmd_dng_Button->setIsSelectionValid(state);
    statsPrevButton->setIsSelectionValid(state);
    filterButton->setIsSelectionValid(state);
    menuButton->setIsSelectionValid(state);
    toggleViewButton->setIsSelectionValid(state);
    toggleUpButton->setIsSelectionValid(state);
    toggleDownButton->setIsSelectionValid(state);
    toggleLeftButton->setIsSelectionValid(state);
    toggleRightButton->setIsSelectionValid(state);
}

void GameStateDeckViewer::RenderButtons()
{
    if(mView->deck() != mySideboard && mView->deck() != myCommandZone && mView->deck() != myDungeonZone)
        toggleDeckButton->Render();
    sellCardButton->Render();
    if(mView->deck() != myDeck)
        sb_cmd_dng_Button->Render();
    if(mView->deck() != mySideboard && mView->deck() != myCommandZone && mView->deck() != myDungeonZone)
        filterButton->Render();
    menuButton->Render();
    statsPrevButton->Render();
    toggleViewButton->Render();
    toggleUpButton->Render();
    toggleDownButton->Render();
    toggleLeftButton->Render();
    toggleRightButton->Render();
}

void GameStateDeckViewer::setupView(GameStateDeckViewer::AvailableView view, DeckDataWrapper *deck)
{
    SAFE_DELETE(mView);

    if(view == CAROUSEL_VIEW) mView = NEW CarouselDeckView();
    else if(view == GRID_VIEW) mView = NEW GridDeckView();

    mView->setCollection(playerdata->collection);
    mView->SetDeck(deck);
    updateFilters();
}

void GameStateDeckViewer::toggleView()
{
    if(mCurrentView == CAROUSEL_VIEW)
    {
        mCurrentView = GRID_VIEW;
        toggleViewButton->setText("Carousel");
    }
    else
    {
        mCurrentView = CAROUSEL_VIEW;
        toggleViewButton->setText("Grid");
    }
    setupView(mCurrentView, mView->deck());
}

//The screen for the name and the box: of the deck that is open, or of the one under the cursor in the list
void GameStateDeckViewer::openPersonalize(int deckId)
{
    if (mPersonalize)
        return;
    const bool open = mStage != STAGE_WELCOME && myDeck && myDeck->parent;
    string file, name;
    vector<int> cards;
    if (open)
    {
        file = myDeck->parent->getFilename();
        name = myDeck->parent->meta_name;
        for (int i = 0; i < myDeck->Size(true); ++i) //what is in the deck now, saved or not
        {
            MTGCard * card = myDeck->getCard(i, true);
            if (card && myDeck->count(card) > 0)
                cards.push_back(card->getMTGId());
        }
    }
    else
    {
        DeckMetaData * meta = DeckManager::GetInstance()->getDeckMetaDataById(deckId, false);
        if (!meta)
            return;
        file = meta->getFilename();
        name = meta->getName();
        cards = DeckBoxes::cardsOf(file);
    }
    mDressed = deckId;
    mPersonalize = NEW PersonalizeDeck(deckId, file, name, cards);
    mEngine->ResetInput();
}

void GameStateDeckViewer::closePersonalize()
{
    const string name = mPersonalize->name();
    SAFE_DELETE(mPersonalize);
    DeckMetaData * meta = NULL;
    vector<DeckMetaData *> * decks = DeckManager::GetInstance()->getPlayerDeckOrderList();
    for (size_t i = 0; i < decks->size(); ++i)
        if (decks->at(i) && decks->at(i)->getDeckId() == mDressed)
            meta = decks->at(i);
    if (meta)
        meta->setDeckName(name);
    if (myDeck && myDeck->parent && myDeck->parent->meta_id == mDressed)
    {
#ifdef PSP
        //it is in the file already, unless the deck is new: then leaving asks whether to save it
        if (fileExists(myDeck->parent->getFilename().c_str()))
            mOriginalName = name;
#endif
        myDeck->parent->meta_name = name;
    }
    if (mStage == STAGE_WELCOME)
    {
        const bool switching = mSwitching;
        updateDecks();
        mSwitching = switching;
        welcome_menu->focusOnDeck(mDressed);
    }
    else
    {
        buildEditorMenu();
        deckMenu->focusOn(MENU_ITEM_PERSONALIZE);
    }
    mEngine->ResetInput();
}

void GameStateDeckViewer::Update(float dt)
{   
    mBurn.Update(dt);
    teach();
    mTip.update(dt);
    if (mTip.waits() && !mPersonalize && !options.keypadActive())
    {
        while (const JButton key = mEngine->ReadButton())
            if (mTip.reads(key))
            {
                if (++mTaught > 2)
                    mTaught = 0;
                else if (options.newCard && mView->deck() == myCollection) //to the card they just bought
                    for (int i = myCollection->getCount(); i > 0 && mView->getActiveCard() && mView->getActiveCard()->getMTGId() != options.newCard; --i)
                        mView->changePosition(1);
                break;
            }
        if (mTip.waits())
            return;
    }
    if (mPersonalize)
    {
        mPersonalize->update(dt);
        if (mPersonalize->isClosed())
            closePersonalize();
        return;
    }
    if (options.keypadActive())
    {
        options.keypadUpdate(dt);

        if (newDeckname != "")
        {
            newDeckname = options.keypadFinish();

            if (newDeckname != "")
            {
                if (isAIDeckSave)
                {
                    saveAsAIDeck(newDeckname);
                    isAIDeckSave = false;
                }
                mStage = STAGE_WAITING;
            }
            newDeckname = "";
        }
        //Prevent screen from updating.
        return;
    }
#ifdef PSP
    if (mExploring && mGuideOpen > 0) mGuideOpen = MAX(0.0f, mGuideOpen - dt * 6);
#endif
    hudAlpha = 255 - (int)(MAX(last_user_activity-2.0f, 0) * 500);
    if (hudAlpha < 0) hudAlpha = 0;
#ifdef PSP
    if (mEngine->GetButtonClick(JGE_BTN_SEC) &&
        (subMenu || sbMenu || mStage == STAGE_MENU || mStage == STAGE_WELCOME))
    {
        mEngine->ResetInput();
        MenuSound::play(MenuSound::BACK);
        if (subMenu) { SAFE_DELETE(subMenu); }
        else if (sbMenu) { SAFE_DELETE(sbMenu); }
        else if (mStage == STAGE_MENU) mStage = STAGE_WAITING;
        else ButtonPressed(MENU_DECK_SELECTION, MENU_ITEM_CANCEL);
        return;
    }
#endif
    if (subMenu)
    {
        SimpleMenu * const updated = subMenu;
        updated->Update(dt);
        if (subMenu != updated)
            delete updated; //what was chosen in it opened the next menu (importDeck)
        else if (subMenu->isClosed() || subMenu->isClosing())
        {
            SAFE_DELETE(subMenu);
        }
        return;
    }
    if (sbMenu)
    {
        sbMenu->Update(dt);
        if (sbMenu->isClosed() || sbMenu->isClosing())
        {
            SAFE_DELETE(sbMenu);
        }
        return;
    }
    if (mStage == STAGE_WAITING || mStage == STAGE_ONSCREEN_MENU)
    {
        JButton button = mEngine->ReadButton();
#ifdef PSP
        if (button != JGE_BTN_NONE) mManaTip = mFlyingTip = false;
        // Consume Back here so closing stats keeps the current card in view.
        if (mStage == STAGE_ONSCREEN_MENU || button == JGE_BTN_NEXT || button == JGE_BTN_PREV)
        {
            const int pages = DeckEditorGuide::pageCount(*mStatsWrapper);
            int& page = mStatsWrapper->currentPage;
            if (mStage != STAGE_ONSCREEN_MENU)
            {
                MenuSound::play(MenuSound::TAB);
                mStatsWrapper->updateStats(myDeck);
                page = button == JGE_BTN_NEXT ? 1 : pages;
                mStage = STAGE_ONSCREEN_MENU;
            }
            else if (button == JGE_BTN_NEXT || button == JGE_BTN_RIGHT)
            {
                MenuSound::play(MenuSound::TAB);
                page = page % pages + 1;
            }
            else if (button == JGE_BTN_PREV || button == JGE_BTN_LEFT)
            {
                MenuSound::play(MenuSound::TAB);
                page = page <= 1 ? pages : page-1;
            }
            else if (button == JGE_BTN_SEC || button == JGE_BTN_CANCEL || button == JGE_BTN_OK || button == JGE_BTN_MENU)
            {
                MenuSound::play(MenuSound::BACK);
                page = 0;
                mStage = STAGE_WAITING;
                mEngine->ResetInput();
            }
            last_user_activity = 0;
            return;
        }
#endif
        switch (button)
        {
        case JGE_BTN_LEFT:
        case JGE_BTN_RIGHT:
        case JGE_BTN_UP:
        case JGE_BTN_DOWN:
#ifdef PSP
            if ((button == JGE_BTN_UP || button == JGE_BTN_DOWN) &&
                mView->deck() != myDeck && mView->deck() != myCollection &&
                !(mCurrentView == GRID_VIEW && mView->getActiveCard())) break;
#endif
            if(mView->ButtonPressed(button))
            {
#ifdef PSP
                mExploring = true;
#endif
                last_user_activity = 0;
                mStage = STAGE_WAITING;
            }
            break;
        case JGE_BTN_CANCEL:
            MenuSound::play(MenuSound::CARD);
            options[Options::DISABLECARDS].number = !options[Options::DISABLECARDS].number;
#ifdef PSP
            if (options[Options::DISABLECARDS].number && mView->getActiveCard() &&
                mView->getActiveCard()->data->basicAbilities[Constants::FLYING])
                mFlyingTip = Learning::first(Learning::FLYING);
#endif
            break;
        case JGE_BTN_CTRL:
#ifdef PSP
            if (mCurrentView == GRID_VIEW && mView->ButtonPressed(JGE_BTN_CTRL)) break;
#else
            if (last_user_activity > 0.2)
#endif
            {
                last_user_activity = 0;
                toggleSB_CMD_DNG();
            }
            break;
        case JGE_BTN_PRI:
#ifdef PSP
            if (mCurrentView == GRID_VIEW) mView->ButtonPressed(JGE_BTN_CTRL);
#else
            if (last_user_activity > 0.2)
#endif
            {
                last_user_activity = 0;
                toggleCollection();
            }
            break;
        case JGE_BTN_MAX:
            if (last_user_activity > 0.2)
            {
                last_user_activity = 0;
                toggleView();
            }
            break;
        case JGE_BTN_OK:
        {
#ifdef PSP
            if (!mView->deck()->Size()) break;
#endif
            // verify that none of the buttons fired
            if (userPressedButton())
            {
                Update(dt);
                break;
            }

            int x, y;
            if (mEngine->GetLeftClickCoordinates(x, y))
            {
                mEngine->LeftClickedProcessed();
                if(mView->Click(x, y) != NULL)
                {
                    //addRemove(mView->getActiveCard());
                    choiceAddRemove(mView->getActiveCard());
                }
            }
            else
            {
                if(mView->Click() != NULL)
                {
                    //addRemove(mView->getActiveCard());
                    choiceAddRemove(mView->getActiveCard());
                }
            }

            last_user_activity = 0;
            mStage = STAGE_WAITING;
            break;
        }
        case JGE_BTN_SEC:
#ifdef PSP
            if (mCurrentView == GRID_VIEW && mView->ButtonPressed(JGE_BTN_CTRL)) break;
            if (mView->deck() != myCollection && mView->deck() != myDeck)
            {
                mView->SetDeck(myCollection);
                sb_cmd_dng_Button->setText("View SB");
            }
            else
                requestLeave(false);
            return;
#else
            sellCard();
            break;
#endif

        case JGE_BTN_MENU:
            MenuSound::play(MenuSound::CHOOSE);
            if(mView->deck() == mySideboard || mView->deck() == myCommandZone || mView->deck() == myDungeonZone)
            {
                mView->SetDeck(myCollection);
                sb_cmd_dng_Button->setText("View SB");
            }
            else
            {
                mStage = STAGE_MENU;
                buildEditorMenu();
            }
            break;
        case JGE_BTN_SOUND:
            if (mView->deck() == mySideboard || mView->deck() == myCommandZone || mView->deck() == myDungeonZone)
                break;//SB is for viewing add or remove only
            else if(!mView->ButtonPressed(JGE_BTN_CTRL))
            {
                mStage = STAGE_FILTERS;
                if (!filterMenu)
                {
                    filterMenu = NEW WGuiFilters("Filter by...", NULL);
                    if (source)
                        SAFE_DELETE(source);
                    source = NEW WSrcDeckViewer(myDeck, myCollection);
                    filterMenu->setSrc(source);
                    if (mView->deck() != myDeck) source->swapSrc();
                }
                filterMenu->Entering(JGE_BTN_NONE);
            }
            break;
#ifdef PSP
        default:
            last_user_activity += dt;
#else
        case JGE_BTN_PREV:
            if (last_user_activity < NO_USER_ACTIVITY_HELP_DELAY)
                last_user_activity = NO_USER_ACTIVITY_HELP_DELAY + 1;
            else if ((mStage == STAGE_ONSCREEN_MENU) && (--mStatsWrapper->currentPage < 0)) mStatsWrapper->currentPage = mStatsWrapper->pageCount;
            break;
        case JGE_BTN_NEXT:
            if (last_user_activity < NO_USER_ACTIVITY_HELP_DELAY)
                last_user_activity = NO_USER_ACTIVITY_HELP_DELAY + 1;
            else if ((mStage == STAGE_ONSCREEN_MENU) && (++mStatsWrapper->currentPage > mStatsWrapper->pageCount)) mStatsWrapper->currentPage = 0;
            break;
        default: // no keypress
            if (last_user_activity > NO_USER_ACTIVITY_HELP_DELAY)
            {
                if (mStage != STAGE_ONSCREEN_MENU)
                {
                    mStage = STAGE_ONSCREEN_MENU;
                    onScreenTransition = 1;
                }
                else
                {
                    if (onScreenTransition > 0)
                        onScreenTransition -= 0.05f;
                    else
                        onScreenTransition = 0;
                }
            }
            else
                last_user_activity += dt;
#endif
            break;
        }

    }

    mView->Update(dt);
    if(mView->dirtyFilters)
    {
        updateFilters();
        mView->reloadIndexes();
        mView->dirtyFilters = false;
    }

    if (mStage == STAGE_WELCOME)
        welcome_menu->Update(dt);
    else if (mStage == STAGE_MENU)
        deckMenu->Update(dt);
    else if (mStage == STAGE_FILTERS)
    {
        JButton key = mEngine->ReadButton();
        if (filterMenu)
        {
            if (key == JGE_BTN_CTRL)
            {
                //useFilter = 0;
                filterMenu->Finish(true);
                filterMenu->Update(dt);
                mView->reloadIndexes();
                return;
            }
            if (!filterMenu->isFinished())
            {
                filterMenu->CheckUserInput(key);
                filterMenu->Update(dt);
                mView->reloadIndexes();
            }
            else
            {
                mStage = STAGE_WAITING;
                updateFilters();
                mView->reloadIndexes();
            }
        }
    }
}

void GameStateDeckViewer::renderOnScreenBasicInfo(float right)
{
    JRenderer *renderer = JRenderer::GetInstance();
    WFont * mFont = WResourceManager::Instance()->GetWFont(Fonts::MAIN_FONT);
    char buffer[256];

    float y = 0;
    int allCopies, nowCopies;
    nowCopies = mView->deck()->getCount(WSrcDeck::FILTERED_COPIES);
    allCopies = mView->deck()->getCount(WSrcDeck::UNFILTERED_COPIES);
    WCardFilter * wc = mView->deck()->getFiltersRoot();

    if (wc)
        sprintf(buffer, _("%s %i of %i cards (%i unique)").c_str(), (mView->deck() == myDeck) ? _("DECK: ").c_str() : " ", nowCopies, allCopies,
                mView->deck()->getCount(WSrcDeck::FILTERED_UNIQUE));
    else
        sprintf(buffer, _("%s%i cards (%i unique)").c_str(), (mView->deck() == myDeck) ? _("DECK: ").c_str() : " ", allCopies,
                mView->deck()->getCount(WSrcDeck::UNFILTERED_UNIQUE));

    float w = mFont->GetStringWidth(buffer);
    PIXEL_TYPE backupColor = mFont->GetColor();

    renderer->FillRoundRect(right - w - 7, y, w + 5, 4, 5, ARGB(hudAlpha/2,0,0,0));
    mFont->SetColor(ARGB(hudAlpha,255,255,255));
    mFont->DrawString(buffer, right, y + 1, JGETEXT_RIGHT);
    mFont->SetColor(backupColor);
}

void GameStateDeckViewer::renderSlideBar()
{
    WFont * mFont = WResourceManager::Instance()->GetWFont(Fonts::MAIN_FONT);

    int total = mView->deck()->Size();
    if (total == 0) return;

    float filler = 25;
    float y = SCREEN_HEIGHT_F - 30;
    float bar_size = SCREEN_WIDTH_F - 2 * filler;
    JRenderer * r = JRenderer::GetInstance();
    int currentPos = mView->getPosition();

    float cursor_pos = bar_size * currentPos / total;

    //r->FillRoundRect(filler + 5, y + 5, bar_size, 0, 4, ARGB(hudAlpha/2,0,0,0));
    //r->DrawLine(filler + cursor_pos + 5, y + 5, filler + cursor_pos + 5, y + 10, ARGB(hudAlpha/2,0,0,0));

    r->FillRoundRect(filler, y, bar_size, 0, 4, ARGB(hudAlpha/2,128,128,128));
    r->DrawRoundRect(filler, y, bar_size, 0, 4, ARGB(hudAlpha/2,0,0,0));
    r->DrawLine(filler + cursor_pos, y, filler + cursor_pos, y + 8, ARGB(hudAlpha,0,255,0));
    char buffer[256];
    string deckname = _("Collection");
    if (mView->deck() == myDeck)
    {
        deckname = _("Deck");
    }
    sprintf(buffer, "%s - %i/%i", deckname.c_str(), currentPos, total);
    mFont->SetColor(ARGB(hudAlpha,255,255,255));
    mFont->DrawString(buffer, SCREEN_WIDTH / 2, y-2, JGETEXT_CENTER);

    mFont->SetColor(ARGB(255,255,255,255));
}

void GameStateDeckViewer::renderDeckBackground()
{
    int max1 = 0;
    int maxC1 = 4;
    int max2 = 0;
    int maxC2 = 4;

    for (int i = 0; i < Constants::NB_Colors - 1; i++)
    {
        int value = myDeck->getCount(i);
        if (value > max1)
        {
            max2 = max1;
            maxC2 = maxC1;
            max1 = value;
            maxC1 = i;
        }
        else if (value > max2)
        {
            max2 = value;
            maxC2 = i;
        }
    }
    if (max2 < max1 / 2)
    {
        maxC2 = maxC1;
    }
    PIXEL_TYPE colors[] = { ARGB(255, Constants::_r[maxC1], Constants::_g[maxC1], Constants::_b[maxC1]),
                            ARGB(255, Constants::_r[maxC1], Constants::_g[maxC1], Constants::_b[maxC1]),
                            ARGB(255, Constants::_r[maxC2], Constants::_g[maxC2], Constants::_b[maxC2]),
                            ARGB(255, Constants::_r[maxC2], Constants::_g[maxC2], Constants::_b[maxC2]), };

    JRenderer::GetInstance()->FillRect(0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, colors);

}

void GameStateDeckViewer::renderOnScreenMenu()
{
    WFont * font = WResourceManager::Instance()->GetWFont(Fonts::MAIN_FONT);
    font->SetColor(ARGB(255,255,255,255));
    JRenderer * r = JRenderer::GetInstance();
    float pspIconsSize = 0.5;
    float fH = font->GetHeight() + 1;

    float leftTransition = onScreenTransition * 84;
    float rightTransition = onScreenTransition * 204;
    float leftPspX = 40 - leftTransition;
    float leftPspY = SCREEN_HEIGHT / 2 - 20;
    float rightPspX = SCREEN_WIDTH - 100 + rightTransition;
    float rightPspY = SCREEN_HEIGHT / 2 - 20;

#ifdef TOUCH_ENABLED
    bool renderPSPIcons = false;
#else
    bool renderPSPIcons = true;
#endif
    
    if (mStatsWrapper->currentPage == 0)
    {
        //FillRects
        r->FillRect(0 - (onScreenTransition * 84), 0, 84, SCREEN_HEIGHT, ARGB(128,0,0,0));
        r->FillRect(SCREEN_WIDTH - 204 + (onScreenTransition * 204), 0, 204, SCREEN_HEIGHT, ARGB(128,0,0,0));
        if (renderPSPIcons)
        {
            //LEFT PSP CIRCLE render
            r->FillCircle(leftPspX, leftPspY, 40, ARGB(128,50,50,50));
            
            r->RenderQuad(pspIcons[0].get(), leftPspX, leftPspY - 20, 0, pspIconsSize, pspIconsSize);
            r->RenderQuad(pspIcons[1].get(), leftPspX, leftPspY + 20, 0, pspIconsSize, pspIconsSize);
            r->RenderQuad(pspIcons[2].get(), leftPspX - 20, leftPspY, 0, pspIconsSize, pspIconsSize);
            r->RenderQuad(pspIcons[3].get(), leftPspX + 20, leftPspY, 0, pspIconsSize, pspIconsSize);
            
            font->DrawString(_("Prev."), leftPspX - 35, leftPspY - 15);
            font->DrawString(_("Next"), leftPspX + 15, leftPspY - 15);
            font->DrawString(_("card"), leftPspX - 35, leftPspY);
            font->DrawString(_("card"), leftPspX + 15, leftPspY);
            font->DrawString(_("Next edition"), leftPspX - 33, leftPspY - 35);
            font->DrawString(_("Prev. edition"), leftPspX - 33, leftPspY + 25);
            
            //RIGHT PSP CIRCLE render
            r->FillCircle(rightPspX + (onScreenTransition * 204), rightPspY, 40, ARGB(128,50,50,50));
            ButtonHints::draw(JGE_BTN_OK, rightPspX + 20, rightPspY, pspIconsSize);
            ButtonHints::draw(JGE_BTN_CANCEL, rightPspX, rightPspY - 20, pspIconsSize);
            ButtonHints::draw(JGE_BTN_PRI, rightPspX - 20, rightPspY, pspIconsSize);
            ButtonHints::draw(JGE_BTN_SEC, rightPspX, rightPspY + 20, pspIconsSize);
            
            font->DrawString(_("Toggle Images"), rightPspX - 35, rightPspY - 40);
            
            if (mView->deck() == myCollection)
            {
                font->DrawString(_("Add card"), rightPspX + 20, rightPspY - 15);
                font->DrawString(_("View Deck"), rightPspX - 20, rightPspY - 15, JGETEXT_RIGHT);
            }
            else
            {
                font->DrawString(_("Remove card"), rightPspX + 20, rightPspY - 15);
                font->DrawString(_("View Collection"), rightPspX - 20, rightPspY - 15, JGETEXT_RIGHT);
            }
            font->DrawString(_("Sell card"), rightPspX - 30, rightPspY + 20);
            //Bottom menus
            font->DrawString(_("menu"), SCREEN_WIDTH - 35 + rightTransition, SCREEN_HEIGHT - 15);
            font->DrawString(_("filter"), SCREEN_WIDTH - 95 + rightTransition, SCREEN_HEIGHT - 15);

            if (mView->deck() == myCollection)
            {
                font->DrawString(_("in: collection"), 5 - leftTransition, 5);
                font->DrawString(ButtonHints::text("Use {pri} to view your deck,"), SCREEN_WIDTH - 200 + rightTransition, 5);
            }
            else
            {
                font->DrawString(_("in: deck"), 5 - leftTransition, 5);
                font->DrawString(ButtonHints::text("Use {pri} to view collection,"), SCREEN_WIDTH - 200 + rightTransition, 5);
            }
            
            font->DrawString(ButtonHints::text("Press {prev}/{next} to cycle through"), SCREEN_WIDTH - 200 + rightTransition, 5 + fH);
            font->DrawString(_("deck statistics."), SCREEN_WIDTH - 200 + rightTransition, 5 + fH * 2);
        }
        else
        {
            // print stuff here about the editor commands
            float textYOffset = SCREEN_HEIGHT_F/2;
            font->DrawString(_("Click on the card image"), SCREEN_WIDTH - 200 + rightTransition, textYOffset - (2 * fH));
            if (mView->deck() == myCollection)
                font->DrawString(_("to add card to deck."), SCREEN_WIDTH - 200 + rightTransition, textYOffset - fH);
            else
                font->DrawString(_("to remove card from deck."), SCREEN_WIDTH - 200 + rightTransition, textYOffset - fH);
        }
        //Your Deck Information
        char buffer[300];
        int nb_letters = 0;
        int value = myDeck->getCount(WSrcDeck::UNFILTERED_COPIES);
        int sb_value = mySideboard->getCount(WSrcDeck::UNFILTERED_COPIES);
        int cmd_value = myCommandZone->getCount(WSrcDeck::UNFILTERED_COPIES);
        int dng_value = myDungeonZone->getCount(WSrcDeck::UNFILTERED_COPIES);
        sprintf(buffer, _("Your Deck: %i cards.\nSideboard: %i cards.\nCommanders: %i cards.\nDungeons: %i cards").c_str(), value, sb_value,cmd_value,dng_value);
        const float infoX = SCREEN_WIDTH - 200 + rightTransition;
        const float infoY = SCREEN_HEIGHT_F / 2 + 18;
        SimpleMenu::RenderPanel(infoX - 6, infoY - 5, 170, 4 * fH + 34);
        font->DrawString(buffer, infoX, infoY);

        for (int j = 0; j < Constants::NB_Colors; j++)
        {
            int value = myDeck->getCount(j);
            if(value > 0)
            {
                r->RenderQuad(mIcons[j].get(), infoX + 8 + nb_letters * 8, infoY + 4 * fH + 8, 0, 0.45f, 0.45f);
                sprintf(buffer, "%i", value);
                DeckEditorGuide::centred(buffer, infoX + 8 + nb_letters * 8, infoY + 4 * fH + 14, 21);
                nb_letters += 3;
            }
        }

    }
    else
    {
        mStatsWrapper->updateStats( myDeck );;

        char buffer[300];

        leftTransition = -(onScreenTransition / 2) * SCREEN_WIDTH;
        rightTransition = -leftTransition;

        r->FillRect(0 + leftTransition, 0, SCREEN_WIDTH / 2, SCREEN_HEIGHT, ARGB(128,0,0,0));
        r->FillRect(SCREEN_WIDTH / 2 + rightTransition, 0, SCREEN_WIDTH / 2, SCREEN_HEIGHT, ARGB(128,0,0,0));
        r->FillRect(10 + leftTransition, 10, SCREEN_WIDTH / 2 - 10, SCREEN_HEIGHT - 20, ARGB(128,0,0,0));
        r->FillRect(SCREEN_WIDTH / 2 + rightTransition, 10, SCREEN_WIDTH / 2 - 10, SCREEN_HEIGHT - 20, ARGB(128,0,0,0));
#ifndef TOUCH_ENABLED
        font->DrawString(_("menu"), SCREEN_WIDTH - 35 + rightTransition, SCREEN_HEIGHT - 15);
        font->DrawString(_("filter"), SCREEN_WIDTH - 95 + rightTransition, SCREEN_HEIGHT - 15);
#endif
        int nb_letters = 0;
        float posX, posY;
        DWORD graphColor;

        graphColor = ARGB(200, 155, 155, 155);
        string STATS_TITLE_FORMAT = _("%i: %s");

        switch (mStatsWrapper->currentPage)
        {
        case 1: // Counts, price
            // Title
            sprintf(buffer, STATS_TITLE_FORMAT.c_str(), mStatsWrapper->currentPage, _("Statistics Summary").c_str());
            font->DrawString(buffer, 10 + 20 + leftTransition, 10);

            posY = 30;
            posX = 180;
            sprintf(buffer, _("Your Deck: %i cards").c_str(), mStatsWrapper->cardCount);
            font->DrawString(buffer, 20 + 20 + leftTransition, posY);
            posY += 10;

            // Counts by color
            for (int j = 0; j < Constants::NB_Colors; j++)
            {
                int value = myDeck->getCount(j);
                if (value > 0)
                {
                    sprintf(buffer, "%i", value);
                    font->DrawString(buffer, 38 + nb_letters * 13 + 20 + leftTransition, posY + 5);
                    r->RenderQuad(mIcons[j].get(), 30 + nb_letters * 13 + 20 + leftTransition, posY + 11, 0, 0.5, 0.5);
                    if (value > 9)
                    {
                        nb_letters += 3;
                    }
                    else
                    {
                        nb_letters += 2;
                    }
                }
            }
            posY += 25;

            r->DrawLine(posX - 4 + 20 + leftTransition, posY - 1, posX - 4 + 20 + leftTransition, posY + 177, ARGB(128, 255, 255, 255));
            r->DrawLine(19 + 20 + leftTransition, posY - 1, 19 + 20 + leftTransition, posY + 177, ARGB(128, 255, 255, 255));
            r->DrawLine(posX + 40 + 20 + leftTransition, posY - 1, posX + 40 + 20 + leftTransition, posY + 177, ARGB(128, 255, 255, 255));

            r->DrawLine(20 + 20 + leftTransition, posY - 1, posX + 40 + 20 + leftTransition, posY - 1, ARGB(128, 255, 255, 255));

            font->DrawString(_("Lands"), 20 + 20 + leftTransition, posY);
            sprintf(buffer, _("%i").c_str(), mStatsWrapper->countLands);
            font->DrawString(buffer, posX + 20 + leftTransition, posY);

            posY += 14;
            r->DrawLine(20 + 20 + leftTransition, posY - 1, posX + 40 + 20 + leftTransition, posY - 1, ARGB(128, 255, 255, 255));
            font->DrawString(_("Creatures"), 20 + 20 + leftTransition, posY);
            sprintf(buffer, _("%i").c_str(), mStatsWrapper->countCreatures);
            font->DrawString(buffer, posX + 20 + leftTransition, posY);

            posY += 14;
            r->DrawLine(20 + 20 + leftTransition, posY - 1, posX + 40 + 20 + leftTransition, posY - 1, ARGB(128, 255, 255, 255));
            font->DrawString(_("Spells"), 20 + 20 + leftTransition, posY);
            sprintf(buffer, _("%i").c_str(), mStatsWrapper->countSpells);
            font->DrawString(buffer, posX + 20 + leftTransition, posY);

            posY += 10;
            font->DrawString(_("Instants"), 30 + 20 + leftTransition, posY);
            sprintf(buffer, _("%i").c_str(), mStatsWrapper->countInstants);
            font->DrawString(buffer, posX + 20 + leftTransition, posY);

            posY += 10;
            font->DrawString(_("Enchantments"), 30 + 20 + leftTransition, posY);
            sprintf(buffer, _("%i").c_str(), mStatsWrapper->countEnchantments);
            font->DrawString(buffer, posX + 20 + leftTransition, posY);

            posY += 10;
            font->DrawString(_("Sorceries"), 30 + 20 + leftTransition, posY);
            sprintf(buffer, _("%i").c_str(), mStatsWrapper->countSorceries);
            font->DrawString(buffer, posX + 20 + leftTransition, posY);
            //sprintf(buffer, "Artifacts: %i", stw->countArtifacts);
            //mFont->DrawString(buffer, 20, 123);

            posY += 14;
            r->DrawLine(20 + 20 + leftTransition, posY - 1, posX + 40 + 20 + leftTransition, posY - 1, ARGB(128, 255, 255, 255));

            font->DrawString(_("Average converted mana cost"), 20 + 20 + leftTransition, posY);
            sprintf(buffer, _("%2.2f").c_str(), mStatsWrapper->avgManaCost);
            font->DrawString(buffer, posX + 20 + leftTransition, posY);

            posY += 14;
            r->DrawLine(20 + 20 + leftTransition, posY - 1, posX + 40 + 20 + leftTransition, posY - 1, ARGB(128, 255, 255, 255));
            font->DrawString(_("Probabilities"), 20 + 20 + leftTransition, posY);

            posY += 10;
            font->DrawString(_("No land in 1st hand"), 30 + 20 + leftTransition, posY);
            sprintf(buffer, _("%2.2f%%").c_str(), mStatsWrapper->noLandsProbInTurn[0]);
            font->DrawString(buffer, posX + 20 + leftTransition, posY);

            posY += 10;
            font->DrawString(_("No land in 9 cards"), 30 + 20 + leftTransition, posY);
            sprintf(buffer, _("%2.2f%%").c_str(), mStatsWrapper->noLandsProbInTurn[2]);
            font->DrawString(buffer, posX + 20 + leftTransition, posY);

            posY += 10;
            font->DrawString(_("No creatures in 1st hand"), 30 + 20 + leftTransition, posY);
            sprintf(buffer, _("%2.2f%%").c_str(), mStatsWrapper->noCreaturesProbInTurn[0]);
            font->DrawString(buffer, posX + 20 + leftTransition, posY);

            // Playgame Statistics
            posY += 14;
            r->DrawLine(20 + 20 + leftTransition, posY - 1, posX + 40 + 20 + leftTransition, posY - 1, ARGB(128, 255, 255, 255));
            font->DrawString(_("Playgame statistics"), 20 + 20 + leftTransition, posY);

            posY += 10;
            font->DrawString(_("Games played"), 30 + 20 + leftTransition, posY);
            sprintf(buffer, _("%i").c_str(), mStatsWrapper->gamesPlayed);
            font->DrawString(buffer, posX + 20 + leftTransition, posY);

            posY += 10;
            font->DrawString(_("Victory ratio"), 30 + 20 + leftTransition, posY);
            sprintf(buffer, _("%i%%").c_str(), mStatsWrapper->percentVictories);
            font->DrawString(buffer, posX + 20 + leftTransition, posY);

            posY += 15;
            r->DrawLine(20 + 20 + leftTransition, posY - 1, posX + 40 + 20 + leftTransition, posY - 1, ARGB(128, 255, 255, 255));
            font->DrawString(_("Total price ($)"), 20 + 20 + leftTransition, posY);
            sprintf(buffer, _("%i ").c_str(), mStatsWrapper->totalPrice);
            font->DrawString(buffer, posX + 20 + leftTransition, posY);
            r->DrawLine(20 + 20 + leftTransition, posY + 13, posX + 40 + 20 + leftTransition, posY + 13, ARGB(128, 255, 255, 255));

            break;

        case 5: // Land statistics
            sprintf(buffer, STATS_TITLE_FORMAT.c_str(), mStatsWrapper->currentPage, _("Mana production").c_str());
            font->DrawString(buffer, 10 + 20 + leftTransition, 10);

            font->DrawString(_("Counts of manasources per type and color:"), 20 + 20 + leftTransition, 30);

            posY = 70;

            // Column titles
            for (int j = 0; j < Constants::NB_Colors - 1; j++)
            {
                r->RenderQuad(mIcons[j].get(), 52 + j * 15 + 20 + leftTransition, posY - 10, 0, 0.5, 0.5);
            }

            //font->DrawString(_("C"), 30 + leftTransition, posY-16);
            //font->DrawString(_("Ty"), 27 + leftTransition, posY-16);

            // Horizontal table lines
            r->DrawLine(27 + 20 + leftTransition, posY - 20, 60 + (Constants::NB_Colors - 2) * 15 + 20 + leftTransition, posY - 20,
                        ARGB(128, 255, 255, 255));
            r->DrawLine(27 + 20 + leftTransition, posY - 1, 60 + (Constants::NB_Colors - 2) * 15 + 20 + leftTransition, posY - 1,
                        ARGB(128, 255, 255, 255));
            r->DrawLine(27 + 20 + leftTransition, 2 * 10 + posY + 12, 60 + (Constants::NB_Colors - 2) * 15 + 20 + leftTransition, 2 * 10
                        + posY + 12, ARGB(128, 255, 255, 255));
            r->DrawLine(27 + 20 + leftTransition, 3 * 10 + posY + 14, 60 + (Constants::NB_Colors - 2) * 15 + 20 + leftTransition, 3 * 10
                        + posY + 14, ARGB(128, 255, 255, 255));

            // Vertical table lines
            r->DrawLine(26 + 20 + leftTransition, posY - 20, 26 + 20 + leftTransition, 3 * 10 + posY + 14, ARGB(128, 255, 255, 255));
            r->DrawLine(43 + 20 + leftTransition, posY - 20, 43 + 20 + leftTransition, 3 * 10 + posY + 14, ARGB(128, 255, 255, 255));
            r->DrawLine(60 + 20 + leftTransition + (Constants::NB_Colors - 2) * 15, posY - 20, 60 + 20 + leftTransition
                        + (Constants::NB_Colors - 2) * 15, 3 * 10 + posY + 14, ARGB(128, 255, 255, 255));

            font->DrawString(_("BL"), 27 + 20 + leftTransition, posY);
            font->DrawString(_("NB"), 27 + 20 + leftTransition, posY + 10);
            font->DrawString(_("O"), 30 + 20 + leftTransition, posY + 20);
            font->DrawString(_("T"), 30 + 20 + leftTransition, posY + 33);

            int curCount;

            for (int j = 0; j < Constants::NB_Colors - 1; j++)
            {
                curCount = mStatsWrapper->countBasicLandsPerColor[j];
                if(curCount == 0) {
                    sprintf(buffer, ".");
                } else {
                    sprintf(buffer, "%i", curCount);
                }
                DeckEditorGuide::centred(buffer, 52 + 20 + leftTransition + j * 15, posY, 14);

                curCount = mStatsWrapper->countLandsPerColor[j];
                if(curCount == 0) {
                    sprintf(buffer, ".");
                } else {
                    sprintf(buffer, "%i", curCount);
                }
                DeckEditorGuide::centred(buffer, 52 + 20 + leftTransition + j * 15, posY + 10, 14);

                curCount = mStatsWrapper->countNonLandProducersPerColor[j];
                if(curCount == 0) {
                    sprintf(buffer, ".");
                } else {
                    sprintf(buffer, "%i", curCount);
                }
                DeckEditorGuide::centred(buffer, 52 + 20 + leftTransition + j * 15, posY + 20, 14);

                curCount = mStatsWrapper->countLandsPerColor[j] + mStatsWrapper->countBasicLandsPerColor[j] + mStatsWrapper->countNonLandProducersPerColor[j];
                if(curCount == 0) {
                    sprintf(buffer, ".");
                } else {
                    sprintf(buffer, "%i", curCount);
                }
                DeckEditorGuide::centred(buffer, 52 + 20 + leftTransition + j * 15, posY + 33, 14);
            }

            posY += 55;
            font->DrawString(_("BL - Basic lands"), 20 + 20 + leftTransition, posY);
            posY += 10;
            font->DrawString(_("NB - Non-basic lands"), 20 + 20 + leftTransition, posY);
            posY += 10;
            font->DrawString(_("O - Other (non-land) manasources"), 26 + 20 + leftTransition, posY);
            posY += 10;
            font->DrawString(_("T - Totals"), 26 + 20 + leftTransition, posY);

            break;

        case 6: // Land statistics - in symbols
            sprintf(buffer, STATS_TITLE_FORMAT.c_str(), mStatsWrapper->currentPage, _("Mana production - in mana symbols").c_str());
            font->DrawString(buffer, 10 + 20 + leftTransition, 10);
            font->DrawString(_("Total colored mana symbols in lands' production:"), 20 + 20 + leftTransition, 30);

            int totalProducedSymbols;
            totalProducedSymbols = 0;
            for (int i = 1; i < Constants::NB_Colors - 1; i++)
            {
                totalProducedSymbols += mStatsWrapper->countLandsPerColor[i] + mStatsWrapper->countBasicLandsPerColor[i]; //!! Move to updatestats!
            }

            posY = 50;
            for (int i = 1; i < Constants::NB_Colors - 1; i++)
            {
                if (mStatsWrapper->countLandsPerColor[i] + mStatsWrapper->countBasicLandsPerColor[i] > 0)
                {
                    sprintf(buffer, _("%i").c_str(), mStatsWrapper->countLandsPerColor[i] + mStatsWrapper->countBasicLandsPerColor[i]);
                    font->DrawString(buffer, 20 + leftTransition, posY);
                    sprintf(buffer, _("(%i%%)").c_str(), (int) (100 * (float) (mStatsWrapper->countLandsPerColor[i]
                                                                               + mStatsWrapper->countBasicLandsPerColor[i]) / totalProducedSymbols));
                    font->DrawString(buffer, 33 + 20 + leftTransition, posY);
                    posX = 72;
                    for (int j = 0; j < mStatsWrapper->countLandsPerColor[i] + mStatsWrapper->countBasicLandsPerColor[i]; j++)
                    {
                        r->RenderQuad(mIcons[i].get(), posX + 20 + leftTransition, posY + 6, 0, 0.5, 0.5);
                        posX += ((j + 1) % 10 == 0) ? 17 : 13;
                        if ((((j + 1) % 30) == 0) && (j < mStatsWrapper->countLandsPerColor[i] + mStatsWrapper->countBasicLandsPerColor[i] - 1))
                        {
                            posX = 72;
                            posY += 15;
                        }
                    }
                    posY += 17;
                }
            }

            break;

        case 2: // Mana cost detail
        case 3:
        case 4:
            int (*countPerCost)[Constants::STATS_MAX_MANA_COST + 1];
            int (*countPerCostAndColor)[Constants::STATS_MAX_MANA_COST + 1][Constants::MTG_NB_COLORS + 1];
            float avgCost;

            switch (mStatsWrapper->currentPage)
            { // Nested switch on the same variable. Oh yes.
            case 2: // Total counts
                // Title
                sprintf(buffer, STATS_TITLE_FORMAT.c_str(), mStatsWrapper->currentPage, _("Mana cost detail").c_str());
                font->DrawString(buffer, 10 + 20 + leftTransition, 10);
                font->DrawString(_("Card counts per mana cost:"), 20 + 20 + leftTransition, 30);
                avgCost = mStatsWrapper->avgManaCost;
                countPerCost = &mStatsWrapper->countCardsPerCost;
                countPerCostAndColor = &mStatsWrapper->countCardsPerCostAndColor;
                break;
            case 3: // Creature counts
                // Title
                sprintf(buffer, STATS_TITLE_FORMAT.c_str(), mStatsWrapper->currentPage, _("Mana cost detail - Creatures").c_str());
                font->DrawString(buffer, 10 + 20 + leftTransition, 10);
                font->DrawString(_("Creature counts per mana cost:"), 20 + 20 + leftTransition, 30);
                avgCost = mStatsWrapper->avgCreatureCost;
                countPerCost = &mStatsWrapper->countCreaturesPerCost;
                countPerCostAndColor = &mStatsWrapper->countCreaturesPerCostAndColor;
                break;
            case 4: // Spell counts
                // Title
                sprintf(buffer, STATS_TITLE_FORMAT.c_str(), mStatsWrapper->currentPage, _("Mana cost detail - Spells").c_str());
                font->DrawString(buffer, 10 + 20 + leftTransition, 10);
                font->DrawString(_("Non-creature spell counts per mana cost:"), 20 + 20 + leftTransition, 30);
                avgCost = mStatsWrapper->avgSpellCost;
                countPerCost = &mStatsWrapper->countSpellsPerCost;
                countPerCostAndColor = &mStatsWrapper->countSpellsPerCostAndColor;
                break;
            default:
                countPerCost = NULL;
                countPerCostAndColor = NULL;
                avgCost = 0;
                break;
            }

            posY = 70;

            // Column titles
            for (int j = 0; j < Constants::NB_Colors - 1; j++)
            {
                r->RenderQuad(mIcons[j].get(), 67 + j * 15 + 20 + leftTransition, posY - 10, 0, 0.5, 0.5);
            }

            DeckEditorGuide::centred(_("C").c_str(), 33.5f + 20 + leftTransition, posY - 16, 14);
            DeckEditorGuide::centred(_("#").c_str(), 49.5f + 20 + leftTransition, posY - 16, 16);

            // Horizontal table lines
            r->DrawLine(27 + 20 + leftTransition, posY - 20, 75 + (Constants::NB_Colors - 2) * 15 + 20 + leftTransition, posY - 20,
                        ARGB(128, 255, 255, 255));
            r->DrawLine(27 + 20 + leftTransition, posY - 1, 75 + (Constants::NB_Colors - 2) * 15 + 20 + leftTransition, posY - 1,
                        ARGB(128, 255, 255, 255));
            r->DrawLine(27 + 20 + leftTransition, Constants::STATS_MAX_MANA_COST * 10 + posY + 12, 75 + (Constants::NB_Colors - 2)
                        * 15 + 20 + leftTransition, Constants::STATS_MAX_MANA_COST * 10 + posY + 12, ARGB(128, 255, 255, 255));

            // Vertical table lines
            r->DrawLine(26 + 20 + leftTransition, posY - 20, 26 + 20 + leftTransition, Constants::STATS_MAX_MANA_COST * 10 + posY + 12,
                        ARGB(128, 255, 255, 255));
            r->DrawLine(41 + 20 + leftTransition, posY - 20, 41 + 20 + leftTransition, Constants::STATS_MAX_MANA_COST * 10 + posY + 12,
                        ARGB(128, 255, 255, 255));
            r->DrawLine(58 + 20 + leftTransition, posY - 20, 58 + 20 + leftTransition, Constants::STATS_MAX_MANA_COST * 10 + posY + 12,
                        ARGB(128, 255, 255, 255));
            r->DrawLine(75 + 20 + leftTransition + (Constants::NB_Colors - 2) * 15, posY - 20, 75 + 20 + leftTransition
                        + (Constants::NB_Colors - 2) * 15, Constants::STATS_MAX_MANA_COST * 10 + posY + 12,
                        ARGB(128, 255, 255, 255));

            for (int i = 0; i <= Constants::STATS_MAX_MANA_COST; i++)
            {
                sprintf(buffer, _("%i").c_str(), i);
                DeckEditorGuide::centred(buffer, 33.5f + 20 + leftTransition, posY, 14);
                sprintf(buffer, ((*countPerCost)[i] > 0) ? _("%i").c_str() : ".", (*countPerCost)[i]);
                DeckEditorGuide::centred(buffer, 49.5f + 20 + leftTransition, posY, 16);
                for (int j = 0; j < Constants::NB_Colors - 1; j++)
                {
                    sprintf(buffer, ((*countPerCostAndColor)[i][j] > 0) ? _("%i").c_str() : ".", (*countPerCostAndColor)[i][j]);
                    DeckEditorGuide::centred(buffer, 67 + 20 + leftTransition + j * 15, posY, 14);
                }
                r->FillRect(77.f + 20 + leftTransition + (Constants::NB_Colors - 2) * 15.0f, posY + 2.0f, (*countPerCost)[i] * 5.0f,
                            8.0f, graphColor);
                posY += 10;
            }

            posY += 10;
            sprintf(buffer, _("Average converted mana cost: %2.2f").c_str(), avgCost);
            font->DrawString(buffer, 20 + 20 + leftTransition, posY);
            posY += 15;
            sprintf(buffer, _("C - Converted mana cost. Cards with cost>%i are included in the last row.").c_str(),
                    Constants::STATS_MAX_MANA_COST);
            font->DrawString(buffer, 20 + 20 + leftTransition, posY);
            posY += 10;
            font->DrawString(_("# - Total number of cards with given cost"), 20 + 20 + leftTransition, posY);

            break;

        case 8:
            // Title
            sprintf(buffer, STATS_TITLE_FORMAT.c_str(), mStatsWrapper->currentPage, _("Probabilities").c_str());
            font->DrawString(buffer, 10 + 20 + leftTransition, 10);

            // No lands detail
            float graphScale, graphWidth;
            graphWidth = 100;
            graphScale = (mStatsWrapper->noLandsProbInTurn[0] == 0) ? 0 : (graphWidth / mStatsWrapper->noLandsProbInTurn[0]);
            font->DrawString(_("No lands in first n cards:"), 20 + 20 + leftTransition, 30);

            posY = 50;
            for (int i = 0; i < Constants::STATS_FOR_TURNS; i++)
            {
                sprintf(buffer, _("%i:").c_str(), i + 7);
                font->DrawString(buffer, 30 + 20 + leftTransition, posY);
                sprintf(buffer, _("%2.2f%%").c_str(), mStatsWrapper->noLandsProbInTurn[i]);
                font->DrawString(buffer, 45 + 20 + leftTransition, posY);
                r->FillRect(84 + 20 + leftTransition, posY + 2, graphScale * mStatsWrapper->noLandsProbInTurn[i], 8, graphColor);
                posY += 10;
            }

            // No creatures probability detail
            posY += 10;
            font->DrawString(_("No creatures in first n cards:"), 20 + 20 + leftTransition, posY);
            posY += 20;
            graphScale = (mStatsWrapper->noCreaturesProbInTurn[0] == 0) ? 0 : (graphWidth / mStatsWrapper->noCreaturesProbInTurn[0]);

            for (int i = 0; i < Constants::STATS_FOR_TURNS; i++)
            {
                sprintf(buffer, _("%i:").c_str(), i + 7);
                font->DrawString(buffer, 30 + 20 + leftTransition, posY);
                sprintf(buffer, _("%2.2f%%").c_str(), mStatsWrapper->noCreaturesProbInTurn[i]);
                font->DrawString(buffer, 45 + 20 + leftTransition, posY);
                r->FillRect(84 + 20 + leftTransition, posY + 2, graphScale * mStatsWrapper->noCreaturesProbInTurn[i], 8, graphColor);
                posY += 10;
            }

            break;

        case 7: // Total mana cost per color
            // Title
            sprintf(buffer, STATS_TITLE_FORMAT.c_str(), mStatsWrapper->currentPage, _("Mana cost per color").c_str());
            font->DrawString(buffer, 10 + 20 + leftTransition, 10);

            font->DrawString(_("Total colored mana symbols in cards' casting costs:"), 20 + 20 + leftTransition, 30);

            posY = 50;
            for (int i = 1; i < Constants::NB_Colors - 1; i++)
            {
                if (mStatsWrapper->totalCostPerColor[i] > 0)
                {
                    sprintf(buffer, _("%i").c_str(), mStatsWrapper->totalCostPerColor[i]);
                    font->DrawString(buffer, 20 + leftTransition, posY);
                    sprintf(buffer, _("(%i%%)").c_str(), (int) (100 * (float) mStatsWrapper->totalCostPerColor[i] / mStatsWrapper->totalColoredSymbols));
                    font->DrawString(buffer, 33 + leftTransition, posY);
                    posX = 72;
                    for (int j = 0; j < mStatsWrapper->totalCostPerColor[i]; j++)
                    {
                        r->RenderQuad(mIcons[i].get(), posX + 20 + leftTransition, posY + 6, 0, 0.5, 0.5);
                        posX += ((j + 1) % 10 == 0) ? 17 : 13;
                        if ((((j + 1) % 30) == 0) && (j < mStatsWrapper->totalCostPerColor[i] - 1))
                        {
                            posX = 72;
                            posY += 15;
                        }
                    }
                    posY += 17;
                }
            }
            break;

        case 9: // Victory statistics
            // Title
            sprintf(buffer, STATS_TITLE_FORMAT.c_str(), mStatsWrapper->currentPage, _("Victory statistics").c_str());
            font->DrawString(buffer, 10 + 20 + leftTransition, 10);

            font->DrawString(_("Victories against AI:"), 20 + 20 + leftTransition, 30);

            sprintf(buffer, _("Games played: %i").c_str(), mStatsWrapper->gamesPlayed);
            font->DrawString(buffer, 20 + 20 + leftTransition, 45);
            sprintf(buffer, _("Victory ratio: %i%%").c_str(), mStatsWrapper->percentVictories);
            font->DrawString(buffer, 20 + 20 + leftTransition, 55);

            int AIsPerColumn = 19;
            posY = 70;
            posX = 20;

            // ToDo: Multiple pages when too many AI decks are present
            for (int i = 0; i < (int) mStatsWrapper->aiDeckStats.size(); i++)
            {
                sprintf(buffer, _("%.14s").c_str(), mStatsWrapper->aiDeckNames.at(i).c_str());
                font->DrawString(buffer, posX + (i < 2 * AIsPerColumn ? leftTransition : rightTransition), posY);
                sprintf(buffer, _("%i/%i").c_str(), mStatsWrapper->aiDeckStats.at(i).victories, mStatsWrapper->aiDeckStats.at(i).nbgames);
                font->DrawString(buffer, posX + (i < AIsPerColumn ? leftTransition : rightTransition) + 80, posY);
                sprintf(buffer, _("%i%%").c_str(), mStatsWrapper->aiDeckStats.at(i).percentVictories());
                font->DrawString(buffer, posX + (i < AIsPerColumn ? leftTransition : rightTransition) + 110, posY);
                posY += 10;
                if (((i + 1) % AIsPerColumn) == 0)
                {
                    posY = 70;
                    posX += 155;
                }
            }
            break;
        }
    }
}

void GameStateDeckViewer::Render()
{
    if (mPersonalize)
    {
        mPersonalize->render();
        return;
    }
    setButtonState(false);
    WFont * mFont = WResourceManager::Instance()->GetWFont(Fonts::MAIN_FONT);
    JRenderer::GetInstance()->ClearScreen(ARGB(0,0,0,0));
#if !defined (PSP)
    //Now it's possibile to randomly use up to 10 background images for deck editor background (if random index is 0, it will be rendered the default "bgdeckeditor.jpg" image).
    JTexture * wpTex = NULL;
    if(kBgFile == ""){
        char temp[4096];
        sprintf(temp, "bgdeckeditor%i.jpg", std::rand() % 10);
        kBgFile.assign(temp);
        wpTex = WResourceManager::Instance()->RetrieveTexture(kBgFile);
        if (wpTex) {
            JQuadPtr wpQuad = WResourceManager::Instance()->RetrieveTempQuad(kBgFile);
            if (wpQuad.get())
                JRenderer::GetInstance()->RenderQuad(wpQuad.get(), 0, 0, 0, SCREEN_WIDTH_F / wpQuad->mWidth, SCREEN_HEIGHT_F / wpQuad->mHeight);
            else {
               kBgFile = "bgdeckeditor.jpg"; //Fallback to default background image for deck editor background.
               wpTex = NULL;
            }
        } else
            kBgFile = "bgdeckeditor.jpg"; //Fallback to default background image for deck editor background.
    }
    if(!wpTex)
        wpTex = WResourceManager::Instance()->RetrieveTexture(kBgFile);
    if (wpTex)
    {
        JQuadPtr wpQuad = WResourceManager::Instance()->RetrieveTempQuad(kBgFile);
        JRenderer::GetInstance()->RenderQuad(wpQuad.get(), 0, 0, 0, SCREEN_WIDTH_F / wpQuad->mWidth, SCREEN_HEIGHT_F / wpQuad->mHeight);
    }
    /*if (mView->deck() == myDeck && mStage != STAGE_MENU)
        renderDeckBackground();*/
#else
    PanelLook::renderParchment(170);
    /*if (mView->deck() == myDeck && mStage != STAGE_MENU)
        renderDeckBackground();*/
#endif
#ifdef PSP
    if (mStage == STAGE_ONSCREEN_MENU)
    {
        DeckEditorGuide::stats(*mStatsWrapper, mIcons);
        return;
    }
#endif
    //Behind the list of decks there is nothing to see. The cards there used to be drawn all the same: seven pictures to load
    if (mStage != STAGE_WELCOME)
    {
        mView->Render();
        mBurn.Render();
    }

    DeckDataWrapper * active = mView->deck();
    const bool collection = active == myCollection;
    const bool deck = active == myDeck;
    const char * zone = deck ? "Deck" : collection ? "Collection" : active == mySideboard ? "Sideboard" :
                        active == myCommandZone ? "Commanders" : "Dungeons";
    //the colour and the filters are for the collection and the deck, not for what lies beside it
    const bool filtered = deck || collection;
    const DeckEditorGuide::Place place = DeckEditorGuide::placeOf(zone, filtered ? mView->filter() : -1, filtered && filterMenu ? filterMenu->getNames() : "", mIcons);

#ifdef PSP
    if (mStage == STAGE_WAITING && !subMenu && !sbMenu && !options.keypadActive())
    {
        const char * nextZone = collection ? "Sideboard" : active == mySideboard ? "Commanders" :
                                active == myCommandZone ? "Dungeons" : "Collection";
        DeckEditorGuide::controls(*mView, *myDeck, mCurrentView == GRID_VIEW, place, nextZone, deck, collection, mGuideOpen);
        if (mManaTip)
            Learning::note(276,157,194,"Mana balance","Try 24 lands in 60 cards.","Match your spell colours.","Press {next} to check your mix.");
        else if (mFlyingTip)
            Learning::flying(276,157,194);
    }
    if (mStage == STAGE_WELCOME) welcome_menu->Render();
#else

    if (mView->deck()->Size() > 0)
    {
        setButtonState(true);
        renderSlideBar();
    }
    else
    {
        mFont->DrawString(_("No Card"), SCREEN_WIDTH / 2, SCREEN_HEIGHT / 2, JGETEXT_CENTER);
    }
    if (mStage == STAGE_ONSCREEN_MENU)
    {
        renderOnScreenMenu();
    }
    else if (mStage == STAGE_WELCOME)
    {
        setButtonState(false);
        welcome_menu->Render();
    }
    else
    {
        setButtonState(true);
        renderOnScreenBasicInfo(DeckEditorGuide::where(place, 290, SCREEN_COLOR(241, 13, 12, 16)) - 14);
    }
#endif
    
    if (mStage == STAGE_MENU)
    {
        setButtonState(false);
        deckMenu->Render();
    }
    
    if (subMenu) subMenu->Render();
    else if (sbMenu) sbMenu->Render();

    if (filterMenu && !filterMenu->isFinished())
    {
        setButtonState(false);
        filterMenu->Render();
    }
    
    if (mStage == STAGE_WELCOME) //below the decks
        mTip.render(18, 150, 186);
    else if (mTip.waits())
        mTip.render(130, 24, 220);
    else //beside the card
        mTip.render(2, 170, 94);
    if (options.keypadActive()) options.keypadRender();

#ifndef PSP
    RenderButtons();
#endif
}

int GameStateDeckViewer::loadDeck(int deckid)
{

#ifdef PSP
    if (mCurrentView == GRID_VIEW) mView->ButtonPressed(JGE_BTN_CTRL);
    if (!mOwnStats)
#else
    if (!mStatsWrapper)
#endif
    {
        DeckManager *deckManager = DeckManager::GetInstance();
        mStatsWrapper = deckManager->getExtendedStatsForDeckId( deckid, MTGCollection(), false );
    }
    
    mStatsWrapper->currentPage = 0;
    mStatsWrapper->pageCount = 9;
    mStatsWrapper->needUpdate = true;

    if (!playerdata) playerdata = NEW PlayerData(MTGCollection());
    SAFE_DELETE(myCollection);
    myCollection = NEW DeckDataWrapper(playerdata->collection);
    myCollection->Sort(WSrcCards::SORT_ALPHA);
    mView->SetDeck(myCollection);

    char deckname[256];
    sprintf(deckname, "deck%i.txt", deckid);
    if (myDeck)
    {
        SAFE_DELETE(myDeck->parent);
        SAFE_DELETE(myDeck);
    }
    myDeck = NEW DeckDataWrapper(NEW MTGDeck(options.profileFile(deckname, "", false).c_str(), MTGCollection()));

#ifdef PSP
    mOriginalName = myDeck->parent->meta_name;
    mManaTip = mFlyingTip = false;
#endif
    // Check whether the cards in the deck are actually available in the player's collection:
    int cheatmode = options[Options::CHEATMODE].number;
    bool bPure = true;
    bool cPure = true;
    for (int i = 0; i < myDeck->Size(true); i++)
    {
        MTGCard * current = myDeck->getCard(i, true);
        int howmanyinDeck = myDeck->count(current);
        for (int i = myCollection->count(current); i < howmanyinDeck; i++)
        {
            bPure = false;
            if (cheatmode)
            { //Are we cheating?
                playerdata->collection->add(current); //Yup, add it to collection permanently.
                myCollection->Add(current);
            }
            else
            {
                myDeck->Remove(current,howmanyinDeck-i); //Nope. Remove it from deck.
                break;
            }
        }

        myCollection->Remove(current, myDeck->count(current));
    }
    if (!bPure)
    {
        myDeck->validate();
        myCollection->validate();
    }
    //sb
    if (mySideboard)
    {
        SAFE_DELETE(mySideboard->parent);
        SAFE_DELETE(mySideboard);
    }
    //cmd
    if (myCommandZone)
    {
        SAFE_DELETE(myCommandZone->parent);
        SAFE_DELETE(myCommandZone);
    }
    //dng
    if (myDungeonZone)
    {
        SAFE_DELETE(myDungeonZone->parent);
        SAFE_DELETE(myDungeonZone);
    }
    //temp deck for sb?
    MTGDeck * sbtempDeck = NEW MTGDeck(MTGCollection());
    if(myDeck->parent)
    {//add cards from sdeboard lists
        if(myDeck->parent->Sideboard.size())
        {
            for(unsigned int j = 0; j < myDeck->parent->Sideboard.size(); j++)
            {
                string cardID = myDeck->parent->Sideboard[j];
                sbtempDeck->add(atoi(cardID.c_str()));
            }
        }
    }
    mySideboard = NEW DeckDataWrapper(sbtempDeck);
    for (int i = 0; i < mySideboard->Size(true); i++)
    {
        MTGCard * current = mySideboard->getCard(i, true);
        int howmanyinDeck = mySideboard->count(current);
        for (int i = myCollection->count(current); i < howmanyinDeck; i++)
        {
            cPure = false;
            if (cheatmode)
            { //Are we cheating?
                playerdata->collection->add(current); //Yup, add it to collection permanently.
                myCollection->Add(current);
            }
            else
            {
                mySideboard->Remove(current,howmanyinDeck-i); //Nope. Remove it from sb.
                break;
            }
        }

        myCollection->Remove(current, mySideboard->count(current));
    }
    if (!cPure)
    {
        mySideboard->validate();
        myCollection->validate();
    }
    //endsb
    //temp deck for cmd?
    MTGDeck * cmdtempDeck = NEW MTGDeck(MTGCollection());
    if(myDeck->parent)
    {//add cards from commanders lists
        if(myDeck->parent->CommandZone.size())
        {
            for(unsigned int j = 0; j < myDeck->parent->CommandZone.size(); j++)
            {
                string cardID = myDeck->parent->CommandZone[j];
                cmdtempDeck->add(atoi(cardID.c_str()));
            }
        }
    }
    myCommandZone = NEW DeckDataWrapper(cmdtempDeck);
    for (int i = 0; i < myCommandZone->Size(true); i++)
    {
        MTGCard * current = myCommandZone->getCard(i, true);
        int howmanyinDeck = myCommandZone->count(current);
        for (int i = myCollection->count(current); i < howmanyinDeck; i++)
        {
            cPure = false;
            if (cheatmode)
            { //Are we cheating?
                playerdata->collection->add(current); //Yup, add it to collection permanently.
                myCollection->Add(current);
            }
            else
            {
                myCommandZone->Remove(current,howmanyinDeck-i); //Nope. Remove it from sb.
                break;
            }
        }

        myCollection->Remove(current, myCommandZone->count(current));
    }
    if (!cPure)
    {
        myCommandZone->validate();
        myCollection->validate();
    }
    //endcmd
    //temp deck for dng?
    MTGDeck * dngtempDeck = NEW MTGDeck(MTGCollection());
    if(myDeck->parent)
    {//add cards from commanders lists
        if(myDeck->parent->DungeonZone.size())
        {
            for(unsigned int j = 0; j < myDeck->parent->DungeonZone.size(); j++)
            {
                string cardID = myDeck->parent->DungeonZone[j];
                dngtempDeck->add(atoi(cardID.c_str()));
            }
        }
    }
    myDungeonZone = NEW DeckDataWrapper(dngtempDeck);
    for (int i = 0; i < myDungeonZone->Size(true); i++)
    {
        MTGCard * current = myDungeonZone->getCard(i, true);
        int howmanyinDeck = myDungeonZone->count(current);
        for (int i = myCollection->count(current); i < howmanyinDeck; i++)
        {
            cPure = false;
            if (cheatmode)
            { //Are we cheating?
                playerdata->collection->add(current); //Yup, add it to collection permanently.
                myCollection->Add(current);
            }
            else
            {
                myDungeonZone->Remove(current,howmanyinDeck-i); //Nope. Remove it from sb.
                break;
            }
        }

        myCollection->Remove(current, myDungeonZone->count(current));
    }
    if (!cPure)
    {
        myDungeonZone->validate();
        myCollection->validate();
    }
    //enddng

    myDeck->Sort(WSrcCards::SORT_ALPHA);
    mySideboard->Sort(WSrcCards::SORT_ALPHA);
    myCommandZone->Sort(WSrcCards::SORT_ALPHA);
    myDungeonZone->Sort(WSrcCards::SORT_ALPHA);
    SAFE_DELETE(filterMenu);
    rebuildFilters();
    mView->reloadIndexes();
    return 1;
}

void GameStateDeckViewer::ButtonPressed(int controllerId, int controlId)
{
    int deckIdNumber = controlId;
    int deckListSize = 0;
    string defaultAiName;
    DeckManager *deckManager = DeckManager::GetInstance();
    vector<DeckMetaData *> * deckList;
    switch (controllerId)
    {
    case MENU_DECK_SELECTION: //Deck menu
        if (controlId == MENU_ITEM_CANCEL)
        {
            if (!mSwitching)
                mParent->DoTransition(TRANSITION_FADE, GAME_STATE_MENU);
            else
                mStage = STAGE_WAITING;

            mSwitching = false;
            break;
        }
        else if (controlId == MENUITEM_MORE_INFO)
        {
            break;
        }
        else if (controlId == MENU_ITEM_CHEAT_MODE)
        { // (PSY) Cheatmode: Complete the collection
            playerdata->collection->complete(); // Add the cards
            playerdata->collection->save(); // Save the new collection
            for (int i = 0; i < setlist.size(); i++)
            { // Update unlocked sets
                GameOptionAward * goa = dynamic_cast<GameOptionAward*> (&options[Options::optionSet(i)]);
                if (goa) goa->giveAward();
            }
            options.save();
            SAFE_DELETE(myCollection);
            myCollection = NEW DeckDataWrapper(playerdata->collection);
            myCollection->Sort(WSrcCards::SORT_ALPHA);
            mView->SetDeck(myCollection);
            rebuildFilters();
            mView->reloadIndexes();
            mStage = STAGE_WELCOME;
            break;
        }
        else if (controlId == MENU_ITEM_IMPORT_DECK)
        {
            importMenu();
            break;
        }
        else if (controlId == MENU_ITEM_PERSONALIZE_LISTED)
        {
            if (welcome_menu->getSelectedDeck())
                openPersonalize(welcome_menu->getSelectedDeckId());
            break;
        }
        mStage = STAGE_WAITING;
        mView->arrive();
        deckList = deckManager->getPlayerDeckOrderList();
        deckListSize = deckList->size();

        if (controlId == MENU_ITEM_NEW_DECK) // new deck option selected
        {
            deckIdNumber = deckList->size() + 1;
            DeckBoxes::forget(deckIdNumber, false); //what was chosen for an older deck with this number
        }
        else if (deckListSize > 0 && controlId <= deckListSize)
            deckIdNumber = deckList->at(controlId - 1)-> getDeckId();
        else
            deckIdNumber = controlId;

        loadDeck(deckIdNumber);
        mStage = STAGE_WAITING;
        break;

    case MENU_DECK_BUILDER: //Save / exit menu
        switch (controlId)
        {

        case MENU_ITEM_SAVE_RETURN_MAIN_MENU:
            saveDeck();
            mParent->DoTransition(TRANSITION_FADE, GAME_STATE_MENU);
            break;

        case MENU_ITEM_PERSONALIZE:
            if (myDeck && myDeck->parent)
                openPersonalize(myDeck->parent->meta_id);
            break;

        case MENU_ITEM_SAVE_AS_AI_DECK:
            // find the next unused ai deck number
            // warn user that once saved, no edits can be made
            // save entire collection to ai as spelled out card with count
            // bring user to main deck editor menu.
            isAIDeckSave = true;
            defaultAiName = myDeck && myDeck->parent ? myDeck->parent->meta_name : "Custom AI Deck";
            options.keypadStart(defaultAiName, &newDeckname);
            options.keypadTitle("Name Custom AI Deck");
#ifdef PSP
            mStage = STAGE_WAITING;
#else
            updateDecks();
            mStage = STAGE_WELCOME;
            mSwitching = true;
#endif
            break;

        case MENU_ITEM_SWITCH_DECKS_NO_SAVE:
#ifdef PSP
            requestLeave(false);
            break;
        case MENU_ITEM_MAIN_MENU:
            requestLeave(true);
            break;
#else
            mStage = STAGE_WELCOME;
            mSwitching = true;
            break;
        case MENU_ITEM_MAIN_MENU:
            mParent->DoTransition(TRANSITION_FADE, GAME_STATE_MENU);
            break;
#endif
        case MENU_ITEM_EDITOR_CANCEL:
            mStage = STAGE_WAITING;
            break;
        case MENU_ITEM_FILTER_BY:
            mStage = STAGE_FILTERS;
            if (!filterMenu) rebuildFilters();
            filterMenu->Entering(JGE_BTN_NONE);
            break;
        case MENU_ITEM_TOGGLE_VIEW:
            mStage = STAGE_WAITING;
            last_user_activity = 0;
            toggleView();
            break;
        case MENU_ITEM_SHARE_DECK:
            mStage = STAGE_WAITING;
            shareDeck();
            break;
        case MENU_ITEM_DELETE_DECK:
            mStage = STAGE_WAITING;
            if (myDeck && myDeck->parent)
            {
                //asked once more, with "No" under the finger
                DeckMetaData * meta = DeckManager::GetInstance()->getDeckMetaDataById(myDeck->parent->meta_id, false);
                string title = _("Delete") + " " + (meta ? meta->getName() : myDeck->parent->meta_name) + "?";
                SAFE_DELETE(subMenu);
                subMenu = NEW SimpleMenu(JGE::GetInstance(), WResourceManager::Instance(), MENU_DECK_DELETE, this, Fonts::MAIN_FONT, SCREEN_WIDTH_F / 2 - 100, SCREEN_HEIGHT_F / 2 - 40, title.c_str());
                subMenu->setBackId(MENU_ITEM_DELETE_NO);
                subMenu->Add(MENU_ITEM_DELETE_NO, _("No, keep it"), "", true);
                subMenu->Add(MENU_ITEM_DELETE_YES, _("Yes, delete it"));
            }
            break;
        }
        break;

#ifdef PSP
    case MENU_LEAVE_EDITOR:
        subMenu->Close();
        mEngine->ResetInput();
        if (controlId == MENU_ITEM_YES || controlId == MENU_ITEM_NO)
            finishLeave(controlId == MENU_ITEM_YES);
        break;
#endif
    case MENU_DECK_IMPORT:
        if (subMenu)
            subMenu->Close();
        if (controlId >= 0 && controlId < (int) mLists.size())
            importDeck(controlId);
        break;

    case MENU_DECK_IMPORTED:
        if (subMenu)
            subMenu->Close();
        if (controlId == MENU_ITEM_YES && mImported > 0)
        {
            mStage = STAGE_WAITING;
            mView->arrive();
            loadDeck(mImported);
            mStage = STAGE_WAITING;
        }
        break;

    case MENU_DECK_SHARED:
        if (subMenu)
            subMenu->Close();
        break;

    case MENU_DECK_DELETE:
        if (controlId == MENU_ITEM_DELETE_YES)
            deleteDeck();
        if (subMenu)
            subMenu->Close();
        break;

    case MENU_CARD_PURCHASE: // Yes/ No sub menu.
        switch (controlId)
        {
        case MENU_ITEM_YES:
        {
            MTGCard * card = mView->getActiveCard();
            if (card)
            {
                float burnX = 0, burnY = 0, burnScale = 1;
                if (mView->placeOf(card, burnX, burnY, burnScale))
                    mBurn.start(card, burnX, burnY, burnScale);
                int rnd = (rand() % 25);
                int price = pricelist->getSellPrice(card);
                playerdata->credits += price;
#ifdef PSP
                SAFE_DELETE(sbMenu);
                mPendingSales = true;
#else
                GameApp::mycredits = playerdata->credits;
#endif
                if (options[Options::SFXVOLUME].number > 0) WResourceManager::Instance()->PlaySample("coin.wav");
                price = price - (rnd * price) / 100;
                pricelist->setPrice(card->getMTGId(), price);
                playerdata->collection->remove(card->getMTGId());
                mView->deck()->Remove(card, 1);
                mView->deck()->validate();
                mStatsWrapper->needUpdate = true;
                mView->reloadIndexes();
            }
        }
        default:
            subMenu->Close();
            break;
        }
        break;

    case SBMENU_CHOICE: // sideboard
        switch (controlId)
        {
        case SBMENU_ADD_NORMAL:
        {
            MTGCard * card = mView->getActiveCard();
            if (card)
                addRemove(card);
            sbMenu->Close();
            break;
        }
        case SBMENU_ADD_SB:
        {
            MTGCard * card = mView->getActiveCard();
            if (card)
                SBaddRemove(card);
            sbMenu->Close();
            break;
        }
        case SBMENU_ADD_CMD:
        {
            MTGCard * card = mView->getActiveCard();
            if (card)
                CMDaddRemove(card);
            sbMenu->Close();
            break;
        }
        case SBMENU_ADD_DNG:
        {
            MTGCard * card = mView->getActiveCard();
            if (card)
                DNGaddRemove(card);
            sbMenu->Close();
            break;
        }
#ifdef PSP
        case SBMENU_SELL:
            if (mView->deck() == myCollection) sellCard();
            break;
#endif
        case SBMENU_ADD_CANCEL:
        default:
            sbMenu->Close();
            break;
        }
    }
}

/*
  to keep actions consistent across the different platforms, we need to branch the way swipes are interpreted.  iOS5 changes
 the way a swipe moves a document on the page.  swipe down is to simulate dragging the page down instead of moving down
 on a page.
 */
void GameStateDeckViewer::OnScroll(int inXVelocity, int inYVelocity)
{
    int magnitude = static_cast<int>( sqrtf( (float )( (inXVelocity * inXVelocity) + (inYVelocity * inYVelocity))));
    
    bool flickHorizontal = (abs(inXVelocity) > abs(inYVelocity));
    bool flickUp = !flickHorizontal && (inYVelocity > 0) ? true : false;
    bool flickRight = flickHorizontal && (inXVelocity < 0) ? true : false;
    
    if (flickHorizontal)
    {
        if(abs(inXVelocity) > 300)
        {
            //FIXME: this 500 is a bit arbitrary
            int numCards = (magnitude / 500) % 8;
            mView->changePositionAnimated(flickRight ? numCards : - numCards);
        }
    }
    else
    {
        if(abs(inYVelocity) > 300)
        {
            //FIXME: this 500 is a bit arbitrary
            int numFilters = (magnitude / 500);
            mView->changeFilterAnimated(flickUp ? numFilters : - numFilters);
        }
    }

    last_user_activity = 0;
}
