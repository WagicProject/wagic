/*
 * GameStateMenu.cpp
 * Main Menu and Loading screen
 */

#include "PrecompiledHeader.h"
#include "MenuSound.h"

#include <math.h>

#include "GameStateMenu.h"
#include "GameStateBinders.h"
#include "DeckMenu.h"
#include "DeckManager.h"
#include "MenuItem.h"
#include "GameApp.h"
#include "MTGCard.h"
#include "Translate.h"
#include "DeckStats.h"
#include "PlayerData.h"
#include "utils.h"
#include "WFont.h"
#include <JLogger.h>
#include "Rules.h"
#include "ModRules.h"
#include "PlayScreen.h"
#include "WelcomeScreen.h"
#include "Learning.h"
#include "Speech.h"
#include "PanelLook.h"

#ifdef NETWORK_SUPPORT
#include <JNetwork.h>
#endif//NETWORK_SUPPORT
#ifdef PSP
#include <pspkernel.h>
#else
#include "Threading.h"
#endif


enum ENUM_MENU_STATE_MAJOR
{
    MENU_STATE_MAJOR_MAINMENU = 0x01,
    MENU_STATE_MAJOR_SUBMENU = 0x02,
    MENU_STATE_MAJOR_LOADING_MENU = 0x03,
    MENU_STATE_MAJOR_LOADING_CARDS = 0x04,
    MENU_STATE_MAJOR_FIRST_TIME = 0x05,
    MENU_STATE_MAJOR_DUEL = 0x06,
    MENU_STATE_MAJOR_LANG = 0x07,
#ifdef NETWORK_SUPPORT
    MENU_STATE_NETWORK_DEFINE = 0x08,
    MENU_STATE_NETWORK_WAIT = 0x09,
#endif //NETWORK_SUPPORT
    MENU_STATE_MAJOR_PLAY = 0x0B,
    MENU_STATE_MAJOR = 0xFF
};

enum ENUM_MENU_STATE_MINOR
{
    MENU_STATE_MINOR_NONE = 0,
    MENU_STATE_MINOR_SUBMENU_CLOSING = 0x100,
    MENU_STATE_MINOR_FADEIN = 0x200,
    MENU_STATE_MINOR = 0xF00
};

namespace
{
    //How long the cards are loaded, in ms, before the moving dots are drawn again
    const unsigned int kLoadSlice = 50;
    //and how long "Play" waits for the picture on a deck box
    const int kPlayWaits = 1000;
}

GameStateMenu::GameStateMenu(GameApp* parent) :
    GameState(parent, "menu"), playScreen(NULL), mPlayWaits(0), welcome(NULL)
{
    mGuiController = NULL;
    subMenuController = NULL;
    gameTypeMenu = NULL;
    //bgMusic = NULL;
    timeIndex = 0;
    mVolume = 0;
    langChoices = false;
    primitivesLoadCounter = -1;
    bgTexture = NULL;
}

GameStateMenu::~GameStateMenu()
{
}

void GameStateMenu::Create()
{
    mGuiController = NULL;
    mReadConf = 0;

    //load all the icon images. Menu icons are managed, so we can do this here.
    int n = 0;
    char buf[512];

    for (int i = 0; i < 5; i++)
    {
        for (int j = 0; j < 2; j++)
        {
#if defined (PSP)
            sprintf(buf, "menuicons%d%d", i, j);
            mIcons[n] = WResourceManager::Instance()->RetrieveQuad("menuicons.png", 2 + i * 36.0f, 2.0f + j * 36.0f, 32.0f, 32.0f, buf);
#else
            sprintf(buf, "miconslarge%d%d", i, j);
            mIcons[n] = WResourceManager::Instance()->RetrieveQuad("miconslarge.png", 4 + i * 72.0f, 4.0f + j * 72.0f, 72.0f, 72.0f, buf);
#endif
            if (mIcons[n])
            {
                mIcons[n]->mHeight = 36.f;
                mIcons[n]->mWidth = 36.f;
                mIcons[n]->SetHotSpot(16, 16);
            }
            n++;
        }
    }

    currentState = MENU_STATE_MAJOR_LOADING_CARDS;
    bool langChosen = false;
    string lang = options[Options::LANG].str;
    if (lang.size())
    {
        string langpath = "lang/";
        langpath.append(lang);
        langpath.append(".txt");
        if (JFileSystem::GetInstance()->FileExists(langpath))
            langChosen = true;
    }
    if (!langChosen)
    {
        currentState = MENU_STATE_MAJOR_LANG | MENU_STATE_MINOR_NONE;
    }
    splashTex = NULL;

    JFileSystem::GetInstance()->scanfolder("sets/", setFolders);
    mCurrentSetFolderIndex = 0;
}

void GameStateMenu::Destroy()
{
    SAFE_DELETE(playScreen);
    SAFE_DELETE(welcome);
    SAFE_DELETE(mGuiController);
    SAFE_DELETE(subMenuController);
    SAFE_DELETE(gameTypeMenu);
    PlayScreen::forgetAhead();
    WResourceManager::Instance()->Release(bgTexture);
}

void GameStateMenu::Start()
{
    mQuiet = 0;
    mLost.stop();
    LOG("GameStateMenu::Start");
    JRenderer::GetInstance()->EnableVSync(true);
    SAFE_DELETE(subMenuController);
    SAFE_DELETE(mGuiController);
    SAFE_DELETE(playScreen);
    SAFE_DELETE(welcome);
    PlayScreen::forgetAhead();

#if defined (PSP)
    GameApp::playMusic("Track0.mp3");
#else
    // Now it's possibile to randomly use up to 20 new sound tracks for main menu (if random index is 20, it will be played the default "Track0.mp3").
    char temp[4096];
    string musicFilename = "";
    sprintf(temp, "MainMenu/TrackMenu%i.mp3", std::rand() % 21);
    musicFilename.assign(temp);
    musicFilename = WResourceManager::Instance()->musicFile(musicFilename);
    if (musicFilename.length() < 1 || !FileExists(musicFilename))
        musicFilename = "Track0.mp3";
    GameApp::playMusic(musicFilename);
#endif

    hasChosenGameType = false;
    mParent->gameType = GAME_TYPE_CLASSIC;
    //Manual clean up of some cache Data. Ideally those should clean themselves up, so this is kind of a hack for now
    WResourceManager::Instance()->ClearUnlocked();

#if defined (PSP)
    bgTexture = WResourceManager::Instance()->RetrieveTexture("pspmenutitle.png", RETRIEVE_LOCK);
    mBg = WResourceManager::Instance()->RetrieveQuad("pspmenutitle.png", 0, 0, 0, 0); // Create background quad for rendering.
#else
    bgTexture = WResourceManager::Instance()->RetrieveTexture("menutitle.png", RETRIEVE_LOCK);
    mBg = WResourceManager::Instance()->RetrieveQuad("menutitle.png", 0, 0, 0, 0); // Create background quad for rendering.
#endif

    if (mBg)
        mBg->SetHotSpot(mBg->mWidth/2, 0);

    if (MENU_STATE_MAJOR_PLAY == (currentState & MENU_STATE_MAJOR)) //left from there
        currentState = MENU_STATE_MAJOR_MAINMENU;
    if (MENU_STATE_MAJOR_MAINMENU == (currentState & MENU_STATE_MAJOR))
    {
        currentState = MENU_STATE_MAJOR_MAINMENU;
        //back in the menu the player came from, on the entry they had chosen
        const GameApp::MenuPlace place = mParent->menuPlace;
        //after the first duel the icon of the shop glows, and after that the one of the deck editor: once, the player gets to see it
        static bool shown = false;
        if (place == GameApp::MENU_PLACE_PLAY && !shown && Learning::shopCalls())
            shown = true;
        else if (place == GameApp::MENU_PLACE_PLAY)
        {
            openPlayScreen();
            //the screen is black: the main menu would be seen for a moment
            while (mPlayWaits && !playScreen->ready() && JGEGetTime() - mPlayWaits < kPlayWaits)
            {
#ifdef PSP
                WResourceManager::Instance()->LoadPictures(sceKernelGetSystemTimeLow() + 20000);
#else
                boost::this_thread::sleep(boost::posix_time::milliseconds(5));
#endif
            }
            mPlayWaits = 0;
        }
        else if (place == GameApp::MENU_PLACE_FIRST_DECK)
            welcome = NEW WelcomeScreen(mParent, WelcomeScreen::DECKS);
        currentState = currentState | MENU_STATE_MINOR_FADEIN;
    }
    mParent->menuPlace = GameApp::MENU_PLACE_MAIN;

    wallpaper = "";
}

void GameStateMenu::refreshCredits()
{
    PlayerData playerData;
    GameApp::mycredits = playerData.credits;
}

int GameStateMenu::nextSetFolder(const string & root, const string & file)
{
    bool found = false;
    while (!found && (mCurrentSetFolderIndex < setFolders.size()))
    {
        vector<string> folders;
        folders.push_back(root);
        folders.push_back(setFolders[mCurrentSetFolderIndex]);
        mCurrentSetFileName = buildFilePath(folders, file);
        
        if (JFileSystem::GetInstance()->FileExists(mCurrentSetFileName))
        {
            mCurrentSetName = setFolders[mCurrentSetFolderIndex];
            if (mCurrentSetName.length() && (mCurrentSetName[mCurrentSetName.length() - 1] == '/'))
                mCurrentSetName.resize(mCurrentSetName.length() - 1);
            found = true;
        }
        mCurrentSetFolderIndex++;
    }

    return found;
}

void GameStateMenu::End()
{
    JRenderer::GetInstance()->EnableVSync(false);

    WResourceManager::Instance()->Release(bgTexture);
    SAFE_DELETE(mGuiController);
    SAFE_DELETE(playScreen);
    SAFE_DELETE(welcome);
    SAFE_DELETE(subMenuController);
    PlayScreen::forgetAhead();
}

namespace
{
    //Where the cursor was in each menu
    int gMainEntry = 0;
}

void GameStateMenu::openPlayScreen()
{
    SAFE_DELETE(playScreen);
    playScreen = NEW PlayScreen(mParent);
    PlayScreen::forgetAhead();
    currentState = MENU_STATE_MAJOR_PLAY;
    mPlayWaits = playScreen->ready() ? 0 : JGEGetTime();
}

//The player's decks and then the opponents are read while the player goes through the menus: one of them every other frame
void GameStateMenu::readAhead()
{
    static bool now = false;
    now = !now;
    if (now && !(currentState & MENU_STATE_MINOR) && !DeckManager::GetInstance()->readOwnAhead())
        DeckManager::GetInstance()->readAhead(options[Options::CHEATMODEAIDECK].number ? 1000 : options[Options::AIDECKS_UNLOCKED].number);
}

string GameStateMenu::loadRandomWallpaper()
{
    if (wallpaper.size())
        return wallpaper;

    vector<string> wallpapers;
    izfstream file;
    if (! JFileSystem::GetInstance()->openForRead(file, "themes/" + options[Options::ACTIVE_THEME].str + "/wallpapers.txt")) // Added to search wallpaers in theme folder before default folder.
        if (! JFileSystem::GetInstance()->openForRead(file, "graphics/wallpapers.txt"))
            return wallpaper;

    string s;
    while (std::getline(file, s))
    {
        if (!s.size())
            continue;
        if (s[s.size() - 1] == '\r')
            s.erase(s.size() - 1); //Handle DOS files
        wallpapers.push_back(s);
    }
    file.close();

    if (wallpapers.empty())
        return wallpaper;
    int rnd = rand() % (wallpapers.size());
    wallpaper = wallpapers[rnd];
    return wallpaper;

}

string GameStateMenu::getLang(string s)
{
    if (!s.size())
        return "";
    if (s[s.size() - 1] == '\r')
        s.erase(s.size() - 1); //Handle DOS files
    size_t found = s.find("#LANG:");
    if (found != 0)
        return "";
    return s.substr(6);
}

void GameStateMenu::setLang(int id)
{
    if(id != kCancelMenuID)
    {
        options[Options::LANG].str = langs[id - 1];
    }
    options.save();
}

void GameStateMenu::loadLangMenu()
{
    LOG("GameStateMenu::loadLangMenu");
    subMenuController = NEW SimpleMenu(JGE::GetInstance(), WResourceManager::Instance(), MENU_LANGUAGE_SELECTION, this, Fonts::MENU_FONT, 150, 60);
    if (!subMenuController)
        return;

    vector<string> langFiles = JFileSystem::GetInstance()->scanfolder("lang/");
    for (size_t i = 0; i < langFiles.size(); ++i)
    {
        izfstream file;
        string filePath = "lang/";
        filePath.append(langFiles[i]);
        if (! JFileSystem::GetInstance()->openForRead(file, filePath))
            continue;

        string s;
        string lang;

        if (std::getline(file, s))
        {
            lang = getLang(s);
        }

        file.close();

        if (lang.size())
        {
            langChoices = true;
            string filen = langFiles[i];
            langs.push_back(filen.substr(0, filen.size() - 4));
            subMenuController->Add(langs.size(), lang.c_str());
        }
    }
    LOG("GameStateMenu::loadLangMenu - Done");
}

void GameStateMenu::listPrimitives()
{
    LOG("GameStateMenu::listPrimitives");
    vector<string> primitiveFiles = JFileSystem::GetInstance()->scanfolder("sets/primitives/");

    if (!primitiveFiles.size())
    {
        DebugTrace("GameStateMenu.cpp:WARNING:Primitives folder is missing");
        primitivesLoadCounter = 0;
        return;
    }

    for (size_t i = 0; i < primitiveFiles.size(); ++i)
    {
        string filename = "sets/primitives/";
        filename.append(primitiveFiles[i]);

        if (! JFileSystem::GetInstance()->FileExists(filename))
            continue;
        primitives.push_back(filename);
    }
    primitivesLoadCounter = 0;
    LOG("GameStateMenu::listPrimitives - Done");
}

void GameStateMenu::ensureMGuiController()
{
    if (!mGuiController)
    {
        mGuiController = NEW JGuiController(JGE::GetInstance(), 100, this);
        if (mGuiController)
        {
            WFont * mFont = WResourceManager::Instance()->GetWFont(Fonts::MENU_FONT);
            mFont->SetColor(ARGB(255,255,255,255));
            vector<ModRulesMainMenuItem *>items = gModRules.menu.main;

            int numItems = (int)items.size();
            float startX = 80.f;
            float totalSize = SCREEN_WIDTH_F - (2 * startX);
            float space = 0;
            if (numItems < 2)
                startX = SCREEN_WIDTH_F/2;
            else 
                space = totalSize/(numItems - 1);

            for (size_t i = 0; i < items.size(); ++i) {
                ModRulesMainMenuItem * item = items[i];
                int iconId = (item->mIconId - 1) * 2;
                mGuiController->Add(NEW MenuItem(
                    item->mActionId, 
                    mFont, item->mDisplayName, 
                    startX + (i * space), 40 + SCREEN_HEIGHT / 2, 
                    mIcons[iconId].get(), mIcons[iconId + 1].get(),
                    item->mParticleFile.c_str(), WResourceManager::Instance()->GetQuad("particles").get(),
                    (i == 0)));
            }
            mGuiController->focusOn(gMainEntry);

            JQuadPtr jq = WResourceManager::Instance()->RetrieveQuad("button_shoulder.png", 0, 0, 0, 0, "menu_shoulder", RETRIEVE_MANAGE);//I set this transparent, don't remove button_shoulder.png
            if (!jq.get()) return;
            jq->SetHFlip(false);
            jq->mWidth = 64.f;
            jq->mHeight = 32.f;
            jq->SetColor(ARGB(abs(255),255,255,255));
            mFont = WResourceManager::Instance()->GetWFont(Fonts::OPTION_FONT);
            vector<ModRulesOtherMenuItem *>otherItems = gModRules.menu.other;
            //one item for each shoulder button: the left one at the left, the right one at the right
            bool leftUsed = false, rightUsed = false;
            for (size_t i = 0; i < otherItems.size(); ++i) {
                bool left = otherItems[i]->mKey == JGE_BTN_PREV;
                if (left ? leftUsed : rightUsed) continue;
                (left ? leftUsed : rightUsed) = true;
                mGuiController->Add(NEW OtherMenuItem(
                                       otherItems[i]->mActionId,
                                       mFont, otherItems[i]->mDisplayName,
                                       left ? 0.f : SCREEN_WIDTH - 64, SCREEN_HEIGHT_F-26.f,
                                       jq.get(), jq.get(), otherItems[i]->mKey, false
                                       ));
            }
        }
    }
}

//Load sets until all are loaded (returns true) or 50ms have passed (returns false), also within a large one. The loading screen
//is still refreshed several times a second, but small sets don't each wait for the next frame.
bool GameStateMenu::loadNextSets()
{
    const unsigned int start = JGEGetTime();
    bool moreSets = true;
    while (moreSets)
    {
        if (!mReadConf)
            mReadConf = 1;
        else if (!MTGCollection()->loadSlice(mCurrentSetFileName, setlist.Add(mCurrentSetName), cardFile, start, kLoadSlice))
            return false;
        moreSets = nextSetFolder("sets/", "_cards.dat");
        if ((unsigned int)JGEGetTime() - start >= kLoadSlice)
            break;
    }
    return !moreSets;
}

void GameStateMenu::Update(float dt)
{
#ifdef NETWORK_SUPPORT
    if (options.keypadActive())
    {
        options.keypadUpdate(dt);

        if (mParent->mServerAddress != "")
        {
            mParent->mServerAddress = options.keypadFinish();

            if (mParent->mServerAddress != "")
            {
                mParent->mpNetwork = new JNetwork();

                mParent->mpNetwork->connect(mParent->mServerAddress);
                // we let the server choose the game mode
                mParent->gameType = GAME_TYPE_SLAVE;
                      // just to select one, the HOST is in control here.
                mParent->rules = Rules::getRulesByFilename("classic.txt");
                hasChosenGameType = true;
                subMenuController->Close();
                currentState = MENU_STATE_NETWORK_WAIT | MENU_STATE_MINOR_SUBMENU_CLOSING;
            }
            mParent->mServerAddress = "";
        }
        //Prevent screen from updating.
        return;
    }
#endif //NETWORK_SUPPORT

    timeIndex += dt * 2;
    switch (MENU_STATE_MAJOR & currentState)
    {
    case MENU_STATE_MAJOR_LANG:
        if (MENU_STATE_MINOR_NONE == (currentState & MENU_STATE_MINOR))
        {
            if (!subMenuController)
                loadLangMenu();
        }
        if (!langChoices)
        {
            currentState = MENU_STATE_MAJOR_LOADING_CARDS;
            SAFE_DELETE(subMenuController);
        }
        else
            subMenuController->Update(dt);
        break;
    case MENU_STATE_MAJOR_LOADING_CARDS:
        if (primitivesLoadCounter == -1)
        {
#if defined (PSP)
            JGEBoostCpu(true); //Loading the cards is CPU bound: run at 333MHz until all sets are loaded
#endif
            listPrimitives();
            JRenderer::GetInstance()->EnableVSync(false); //Waiting for the screen after each step was a third of the loading time
        }
        if (primitivesLoadCounter < (int) (primitives.size()))
        {
            if (MTGCollection()->loadSlice(primitives[primitivesLoadCounter], MTGSets::INTERNAL_SET,
                cardFile, JGEGetTime(), kLoadSlice))
                ++primitivesLoadCounter;
            break;
        }
        primitivesLoadCounter = primitives.size() + 1;
        if (!loadNextSets())
            break; //continue with the next sets on the next frame
        //All sets are loaded
        {
#if defined (PSP)
            JGEBoostCpu(false); //Back to the speed the PSP had before loading
#endif
            JRenderer::GetInstance()->EnableVSync(true);
            cardFile.release();

            //Reset LimitedCardsMap
            MTGCollection()->limitedCardsMap.clear();

            //Remove temporary translations
            Translator::GetInstance()->tempValues.clear();

            DebugTrace(std::endl << "==" << std::endl <<
                            "Total MTGCards: " << MTGCollection()->collection.size() << std::endl <<
                            "Total CardPrimitives: " << MTGCollection()->primitives.size() << std::endl << "==");

            //Force default, if necessary.
            if (options[Options::ACTIVE_PROFILE].str == "")
                options[Options::ACTIVE_PROFILE].str = "Default";

            //Release splash texture
            WResourceManager::Instance()->Release(splashTex);
            splashTex = NULL;

            //check for deleted collection / first-timer
            if (JFileSystem::GetInstance()->FileExists(options.profileFile(PLAYER_COLLECTION)))
            {
                currentState = MENU_STATE_MAJOR_MAINMENU;
            }
            else
            {
                currentState = MENU_STATE_MAJOR_FIRST_TIME;
            }

            //Reload list of unlocked sets, now that we know about the sets.
            options.reloadProfile();
            refreshCredits();
#ifdef PSP
            //The background of the menus and the pictures of the buttons: from here on they stay, and no menu loads anything
            WResourceManager::Instance()->RetrieveQuad("pspmenupanel.jpg", 0, 0, 0, 0, "menu_parchment", RETRIEVE_MANAGE, TEXTURE_SUB_5551);
            ButtonHints::icon(JGE_BTN_OK);
#endif
            //All major things have been loaded, resize the cache to use it as efficiently as possible
            WResourceManager::Instance()->ResetCacheLimits();
        }
        break;
    case MENU_STATE_MAJOR_FIRST_TIME:
        currentState &= MENU_STATE_MAJOR_MAINMENU;
        options.reloadProfile(); //Handles building a new deck, if needed.
        break;
    case MENU_STATE_MAJOR_MAINMENU: 
        {
            if (!welcome && currentState == MENU_STATE_MAJOR_MAINMENU && WelcomeScreen::isWanted())
                welcome = NEW WelcomeScreen(mParent, WelcomeScreen::QUESTION);
            if (welcome)
            {
                readAhead();
                if (WelcomeScreen::isWanted())
                    welcome->Update(dt);
                break;
            }
            ensureMGuiController();
            //Start: what is not part of playing. Leaving the game (which was one of the five big entries)
            if (MENU_STATE_MINOR_NONE == (currentState & MENU_STATE_MINOR) && !subMenuController && mEngine->GetButtonClick(JGE_BTN_MENU))
            {
                mEngine->ResetInput();
                MenuSound::play(MenuSound::CHOOSE);
                subMenuController = NEW SimpleMenu(JGE::GetInstance(), WResourceManager::Instance(), MENU_FIRST_DUEL_SUBMENU, this, Fonts::MENU_FONT, 150, 60);
#ifdef NETWORK_SUPPORT
                subMenuController->Add(SUBMENUITEM_2PLAYERS, "2 Players");
#endif
#ifdef TESTSUITE
                if (Rules::getRulesByFilename("testsuite.txt"))
                    subMenuController->Add(SUBMENUITEM_TESTSUITE, "Test Suite");
#endif
#ifdef AI_CHANGE_TESTING
                subMenuController->Add(SUBMENUITEM_TESTAI, "AI A/B Testing");
#endif
                subMenuController->Add(MENUITEM_EXIT, _("Exit the game").c_str());
                subMenuController->Add(SUBMENUITEM_CANCEL, _("Cancel").c_str());
                currentState = MENU_STATE_MAJOR_SUBMENU | MENU_STATE_MINOR_NONE;
                break;
            }
            readAhead();
            if (MENU_STATE_MINOR_NONE == (currentState & MENU_STATE_MINOR))
                PlayScreen::fetchAhead();
            if (mGuiController)
                mGuiController->Update(dt);

            {
                static const JButton keys[] = { JGE_BTN_OK, JGE_BTN_SEC, JGE_BTN_PRI, JGE_BTN_CANCEL, JGE_BTN_MENU, JGE_BTN_UP, JGE_BTN_DOWN, JGE_BTN_LEFT, JGE_BTN_RIGHT, JGE_BTN_PREV, JGE_BTN_NEXT };
                mQuiet += dt > 0.05f ? 0.05f : dt;
                for (size_t i = 0; i < sizeof(keys) / sizeof(keys[0]); ++i)
                    if (mEngine->GetButtonState(keys[i])) mQuiet = 0;
                if (mQuiet > 35)
                {
                    mQuiet = -120;
                    mLost.start(SCREEN_HEIGHT_F - 34);
                }
                mLost.update(dt);
            }

            //Hook for Top Menu actions
            vector<ModRulesOtherMenuItem *>items = gModRules.menu.other;
            for (size_t i = 0; i < items.size(); ++i)
            {
                if (mEngine->GetButtonState(items[i]->mKey) && items[i]->getMatchingGameState())
                     mParent->DoTransition(TRANSITION_FADE, items[i]->getMatchingGameState()); //TODO: Add the transition as a parameter in the rules file
            }
            break;
         }
#ifdef NETWORK_SUPPORT
    case MENU_STATE_NETWORK_DEFINE:
        if(MENU_STATE_MINOR_NONE == (currentState & MENU_STATE_MINOR))
        {
            currentState = MENU_STATE_MAJOR_SUBMENU;
            subMenuController = NEW SimpleMenu(JGE::GetInstance(), WResourceManager::Instance(), MENU_FIRST_DUEL_SUBMENU, this, Fonts::MENU_FONT, 150, 60);
            if (subMenuController)
            {
                subMenuController->Add(SUBMENUITEM_HOST_GAME, "Host a game");
                subMenuController->Add(SUBMENUITEM_JOIN_GAME, "Join a game");
                subMenuController->Add(SUBMENUITEM_CANCEL, "Cancel");
            }
        }
        break;
    case MENU_STATE_NETWORK_WAIT:
        if(MENU_STATE_MINOR_NONE == (currentState & MENU_STATE_MINOR))
        {
            if(mParent->mpNetwork->isConnected())
            {
                if(subMenuController) subMenuController->Close();
                currentState = MENU_STATE_MAJOR_DUEL | MENU_STATE_MINOR_SUBMENU_CLOSING;
            }
            else if(!subMenuController)
            {
                string aString;
                mParent->mpNetwork->getServerIp(aString);
                aString = "Waiting for connection to " + aString;

                subMenuController = NEW SimpleMenu(JGE::GetInstance(), WResourceManager::Instance(), MENU_FIRST_DUEL_SUBMENU, this, Fonts::MENU_FONT, 150, 60, aString.c_str());
                if (subMenuController)
                {
                    subMenuController->Add(SUBMENUITEM_CANCEL, "Cancel");
                }
            }
            else{
                if (subMenuController)
                    subMenuController->Update(dt);
                ensureMGuiController();
                mGuiController->Update(dt);
                break;
            }
        }
        break;
#endif //NETWORK_SUPPORT
    case MENU_STATE_MAJOR_SUBMENU:
        readAhead();
        if (subMenuController)
            subMenuController->Update(dt);
        ensureMGuiController();
        mGuiController->Update(dt);
        break;
    case MENU_STATE_MAJOR_PLAY:
        if (mPlayWaits)
        {
            if (playScreen->ready() || JGEGetTime() - mPlayWaits >= kPlayWaits)
                mPlayWaits = 0;
            break;
        }
        readAhead();
        switch (playScreen ? playScreen->Update(dt) : PlayScreen::BACK)
        {
        case PlayScreen::BACK:
            SAFE_DELETE(playScreen);
            currentState = MENU_STATE_MAJOR_MAINMENU;
            break;
        case PlayScreen::STAY:
            break;
        }
        break;
    case MENU_STATE_MAJOR_DUEL:
        if (MENU_STATE_MINOR_NONE == (currentState & MENU_STATE_MINOR))
        {
            mParent->DoTransition(TRANSITION_FADE, mParent->gameType == GAME_TYPE_STORY ? GAME_STATE_STORY : GAME_STATE_DUEL);
            currentState = MENU_STATE_MAJOR_MAINMENU;
        }
    }

    switch (MENU_STATE_MINOR & currentState)
    {
    case MENU_STATE_MINOR_SUBMENU_CLOSING:
        if (!subMenuController)
        { //http://code.google.com/p/wagic/issues/detail?id=379
            currentState &= ~MENU_STATE_MINOR_SUBMENU_CLOSING;
            break;
        }
        if (subMenuController->isClosed())
        {
            SAFE_DELETE(subMenuController);
            currentState &= ~MENU_STATE_MINOR_SUBMENU_CLOSING;
        }
        else
        {
            subMenuController->Update(dt);
        }
        break;
    case MENU_STATE_MINOR_NONE:
        ;// Nothing to do.
    }

    if ((currentState & MENU_STATE_MINOR) == MENU_STATE_MINOR_FADEIN)
    {
        currentState = currentState ^ MENU_STATE_MINOR_FADEIN;
        mParent->DoAnimation(TRANSITION_FADE_IN, 0.15f);
    }
}

void GameStateMenu::Render()
{
    if ((currentState & MENU_STATE_MINOR) == MENU_STATE_MINOR_FADEIN)
        return;

    JRenderer * renderer = JRenderer::GetInstance();
    WFont * mFont = WResourceManager::Instance()->GetWFont(Fonts::MENU_FONT);
    if ((currentState & MENU_STATE_MAJOR) == MENU_STATE_MAJOR_LANG)
    {
    }
    else if ((currentState & MENU_STATE_MAJOR) == MENU_STATE_MAJOR_LOADING_CARDS)
    {
        string wp = loadRandomWallpaper();
        if (wp.size())
        {
            JTexture * wpTex = WResourceManager::Instance()->RetrieveTexture(wp);
            if (wpTex)
            {
                JQuadPtr wpQuad = WResourceManager::Instance()->RetrieveTempQuad(wp);
                renderer->RenderQuad(wpQuad.get(), 0, 0, 0, SCREEN_WIDTH_F / wpQuad->mWidth, SCREEN_HEIGHT_F / wpQuad->mHeight);
            }
        }

        //The card texts are about a quarter of the work, the sets the rest
        const float kTextsShare = 0.25f;
        float done = 0;
        if (primitivesLoadCounter >= 0)
        {
            const float textsDone = primitives.size() ? MIN(1.0f, primitivesLoadCounter / (float) primitives.size()) : 1.0f;
            const float setsDone = setFolders.size() ? MIN(1.0f, mCurrentSetFolderIndex / (float) setFolders.size()) : 0.0f;
            done = kTextsShare * textsDone + (1 - kTextsShare) * (textsDone < 1 ? 0 : setsDone);
        }
        const PIXEL_TYPE goldLeaf = SCREEN_COLOR(255, 214, 178, 96), paleInk = SCREEN_COLOR(230, 214, 204, 180);
        const float barWidth = 150, barX = (SCREEN_WIDTH_F - barWidth) / 2, barY = SCREEN_HEIGHT_F - 30;

        //the picture behind gets darker towards the bottom, so that the line can be read on any of them
        PIXEL_TYPE shade[] = { ARGB(0,0,0,0), ARGB(0,0,0,0), ARGB(215,0,0,0), ARGB(215,0,0,0) };
        renderer->FillRect(0, SCREEN_HEIGHT_F - 90, SCREEN_WIDTH_F, 90, shade);

        if (!options[Options::CLASSICLOADING].number)
        {
            // The same three dots as while waiting for a friend.
            PanelLook::renderDots(SCREEN_WIDTH_F / 2, SCREEN_HEIGHT_F - 28, JGEGetTime() / 1000.0f);
            return;
        }
        const string word = _("Loading");
        mFont->SetColor(ARGB(170,0,0,0));
        mFont->DrawString(word.c_str(), SCREEN_WIDTH_F / 2 + 1, barY - 25 + 1, JGETEXT_CENTER);
        mFont->SetColor(paleInk);
        mFont->DrawString(word.c_str(), SCREEN_WIDTH_F / 2, barY - 25, JGETEXT_CENTER);
        mFont->SetColor(ARGB(255,255,255,255));

        renderer->FillRect(barX, barY + 1, barWidth, 1, SCREEN_COLOR(80, 214, 204, 180));
        const float filled = MAX(2.0f, barWidth * done);
        renderer->FillRect(barX, barY, filled, 2, goldLeaf);
        renderer->FillRect(barX + filled - 2, barY - 1, 2, 4, SCREEN_COLOR(255, 250, 226, 160)); //its bright tip
    }
    else if (playScreen && !mPlayWaits)
    {
        playScreen->Render();
        return;
    }
    else if (welcome)
    {
        welcome->Render();
        return;
    }
    else
    {
        PIXEL_TYPE colors[] = {

        ARGB(255,3,3,0), ARGB(255,8,8,0), ARGB(255,21,21,10), ARGB(255,50,50,30), };
        renderer->FillRect(0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, colors);

        if (mGuiController)
            mGuiController->Render();
        const bool shop = Learning::shopCalls();
        if (!subMenuController && (shop || Learning::editorCalls()))
        {
            const vector<ModRulesMainMenuItem *>& items = gModRules.menu.main;
            const float time = 1 + (float) ((unsigned int) JGEGetTime() % 100000) / 1000;
            for (size_t i = 0; i < items.size(); ++i)
                if (items[i]->mActionId == (shop ? MENUITEM_SHOP : MENUITEM_DECKEDITOR))
                {
                    const float x = items.size() < 2 ? SCREEN_WIDTH_F / 2 : 80 + i * (SCREEN_WIDTH_F - 160) / (items.size() - 1);
                    Speech::glow(x - 24, 40 + SCREEN_HEIGHT_F / 2 - 24, 48, 48, time);
                }
            Speech::say(_(!shop ? "Put a new card into your deck." : Learning::has(Learning::PACK_OPENED) ? "Buy a card for your deck in the shop." : "The shop has a gift for you!"), 135, 234, 210, time);
        }

        if (mBg.get())
            renderer->RenderQuad(mBg.get(), SCREEN_WIDTH_F/2, 2, 0, 256 / mBg->mWidth, 166 / mBg->mHeight);

        //the player's money, on the lower left
        std::ostringstream streamC;
        streamC << "$" << GameApp::mycredits;
        mFont = WResourceManager::Instance()->GetWFont(Fonts::MAIN_FONT);
        mFont->SetScale(0.9f);
        mFont->SetColor(ARGB(150,248,248,255));
        //next to the item of the left shoulder button, when there is one
        float creditsX = 12;
        for (size_t i = 0; i < gModRules.menu.other.size(); ++i)
            if (gModRules.menu.other[i]->mKey == JGE_BTN_PREV) creditsX = 68;
        mFont->DrawString(streamC.str(), creditsX, SCREEN_HEIGHT - 16);
        mLost.render();
        mFont->SetColor(ARGB(255,255,255,255));
        mFont->SetScale(DEFAULT_MAIN_FONT_SCALE);
    }
    if (subMenuController)
    {
        subMenuController->Render();
    }

    if (options.keypadActive()) options.keypadRender();
}

void GameStateMenu::ButtonPressed(int controllerId, int controlId)
{
    DebugTrace("GameStateMenu: controllerId " << controllerId << " selected");
    switch (controllerId)
    {
    case MENU_LANGUAGE_SELECTION:
        if ( controlId == kInfoMenuID )
            break;
        setLang(controlId);
        WResourceManager::Instance()->ReloadWFonts(); // Fix for choosing Chinese language at first time.
        subMenuController->Close();
        currentState = MENU_STATE_MAJOR_LOADING_CARDS | MENU_STATE_MINOR_SUBMENU_CLOSING;
        break;
    case 101:
        options.createUsersFirstDeck(controlId);
        currentState = MENU_STATE_MAJOR_MAINMENU | MENU_STATE_MINOR_NONE;
        break;
    default:
        if (controllerId == 100)
            gMainEntry = controlId;
        switch (controlId)
        {
        case MENUITEM_PLAY:
            openPlayScreen();
            break;

        case MENUITEM_DECKEDITOR:
        case MENUITEM_SHOP:
        case MENUITEM_OPTIONS:
        case MENUITEM_COLLECTION: //what the player owns and has earned: the binders, the sets and the trophies
            mParent->DoTransition(TRANSITION_FADE, ModRulesMenuItem::getMatchingGameState(controlId));
            break;

        case MENUITEM_TROPHIES: //only in the menus of other mods
        case MENUITEM_BINDERS:
            GameStateBinders::openOn(controlId == MENUITEM_BINDERS ? GameStateBinders::TAB_BINDERS : GameStateBinders::TAB_TROPHIES);
            mParent->DoTransition(TRANSITION_FADE, GAME_STATE_BINDERS);
            break;
        case MENUITEM_EXIT:
            mEngine->End();
            break;
#ifdef NETWORK_SUPPORT
        case SUBMENUITEM_2PLAYERS:
            mParent->players[0] = PLAYER_TYPE_HUMAN;
            mParent->players[1] = PLAYER_TYPE_HUMAN;
            if (subMenuController) subMenuController->Close();
            currentState = MENU_STATE_NETWORK_DEFINE | MENU_STATE_MINOR_SUBMENU_CLOSING;
            break;
        case SUBMENUITEM_HOST_GAME:
        {
            if(!mParent->mpNetwork)
            {
                mParent->mpNetwork = new JNetwork();
            }
            mParent->mpNetwork->connect();
            if (subMenuController) subMenuController->Close();
            currentState = MENU_STATE_NETWORK_WAIT | MENU_STATE_MINOR_SUBMENU_CLOSING;
            break;
        }
        case SUBMENUITEM_JOIN_GAME:
        {
            if(!mParent->mpNetwork)
            {
                options.keypadStart("127.0.0.1", &(mParent->mServerAddress), true, true);
                options.keypadTitle("Enter device address to connect");
            }
            break;
        }
#endif //NETWORK_SUPPORT
        case SUBMENUITEM_DEMO:
            mParent->players[0] = PLAYER_TYPE_CPU;
            mParent->players[1] = PLAYER_TYPE_CPU;
            mParent->gameType = GAME_TYPE_DEMO;
            if (subMenuController) subMenuController->Close();
            currentState = MENU_STATE_MAJOR_DUEL | MENU_STATE_MINOR_SUBMENU_CLOSING;
            break;
        case SUBMENUITEM_CANCEL:
        case kInfoMenuID: // Triangle button
            if (subMenuController != NULL)
            {
                if (subMenuController) subMenuController->Close();
            }
#ifdef NETWORK_SUPPORT
            SAFE_DELETE(mParent->mpNetwork);
#endif //NETWORK_SUPPORT
            currentState = MENU_STATE_MAJOR_MAINMENU | MENU_STATE_MINOR_SUBMENU_CLOSING;
            break;
#ifdef AI_CHANGE_TESTING
        case SUBMENUITEM_TESTAI:
             options[Options::AIDECKS_UNLOCKED].number = 5000; //hack to force-test all decks
            mParent->players[0] = PLAYER_TYPE_CPU_TEST;
            mParent->players[1] = PLAYER_TYPE_CPU_TEST;
            mParent->gameType = GAME_TYPE_DEMO;
            if (subMenuController) subMenuController->Close();
            currentState = MENU_STATE_MAJOR_DUEL | MENU_STATE_MINOR_SUBMENU_CLOSING;
            break;
#endif
#ifdef TESTSUITE
       case SUBMENUITEM_TESTSUITE:
            mParent->rules = Rules::getRulesByFilename("testsuite.txt");
            this->hasChosenGameType = true;
            mParent->gameType = GAME_TYPE_CLASSIC;
            mParent->players[0] = PLAYER_TYPE_TESTSUITE;
            mParent->players[1] = PLAYER_TYPE_TESTSUITE;
            if (subMenuController) subMenuController->Close();
            currentState = MENU_STATE_MAJOR_DUEL | MENU_STATE_MINOR_SUBMENU_CLOSING;
            break;
#endif
            default: //Game modes
            this->hasChosenGameType = true;
            mParent->rules = Rules::RulesList[controlId - SUBMENUITEM_END_OFFSET];
            mParent->gameType = (mParent->rules->gamemode); //TODO can we get rid of gameType in the long run, since it is also stored in the rules object ?
            if (subMenuController) subMenuController->Close();
            currentState = MENU_STATE_MAJOR_DUEL | MENU_STATE_MINOR_SUBMENU_CLOSING;
            break;
        }
        break;
    }
}

ostream& GameStateMenu::toString(ostream& out) const
{
    return out << "GameStateMenu ::: mGuiController : " << mGuiController
                 << " ; subMenuController : " << subMenuController
                 << " ; gameTypeMenu : " << gameTypeMenu
                 << " ; hasChosenGameType : " << hasChosenGameType
                 << " ; mIcons : " << mIcons
                 << " ; bgTexture : " << bgTexture
                 << " ; mBg : " << mBg
                 << " ; mCreditsYPos : " << mCreditsYPos
                 << " ; currentState : " << currentState
                 << " ; mVolume : " << mVolume
                 << " ; mCurrentSetName : " << mCurrentSetName
                 << " ; mCurrentSetFileName : " << mCurrentSetFileName
                 << " ; mReadConf : " << mReadConf
                 << " ; timeIndex : " << timeIndex;
}
