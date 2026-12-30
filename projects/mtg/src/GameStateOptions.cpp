#include "PrecompiledHeader.h"
#include "MenuSound.h"
#include "MenuSheet.h"

#include "GameStateOptions.h"
#include "GameStateMenu.h"
#include "GameApp.h"
#include "OptionItem.h"
#include "SimpleMenu.h"
#include "SimplePad.h"
#include "Translate.h"

namespace GameStateOptionsConst
{
    const int kSaveAndBackToMainMenuID = 1;
    const int kBackToMainMenuID = 2;
    const int kNewProfileID = 4;
    const int kReloadID = 5;
    const int kExitID = 7;
}

static std::string kBgFile = "";

GameStateOptions::GameStateOptions(GameApp* parent) :
    GameState(parent, "options"), mReload(false), mAfterSave(0), grabber(NULL), optionsMenu(NULL), optionsTabs(NULL), creditsTab(NULL)
{
    mPreload = 0;
}

GameStateOptions::~GameStateOptions()
{
    kBgFile = ""; //Reset the chosen background.
}

namespace
{
    string fontsWanted()
    {
        std::ostringstream wanted;
        wanted << options[Options::FONT].number << " " << options[Options::LANG].str;
        return wanted.str();
    }
}

void GameStateOptions::addAction(WGuiList * list, const string& name, int action)
{
    list->Add(NEW WGuiButton(NEW WGuiItem(name, WGuiItem::ALIGN_LEFT), -102, action, this));
}

//What is stored is that it is off
void GameStateOptions::addReversed(WGuiList * list, int option, const string& name)
{
    OptionInteger * item = NEW OptionInteger(option, name);
    item->reversed = true;
    list->Add(item);
}

namespace
{
    //A few words about each option, by its name
    const char * const kHelp[][2] = {
        { "Music volume", "How loud the music is." },
        { "SFX volume", "How loud the sounds are." },
        { "Difficulty", "How strong the computer's decks are." },
        { "Economic Difficulty", "How much you win, and what cards cost." },
        { "Order of the decks", "Which decks come first in the lists." },
        { "Sort sets by", "The order of the sets in the lists." },
        { "Minimum Card Grade", "Which cards are loaded, by how well they work. Takes effect when the game starts again." },
        { "Enable Prefetching", "Loads card pictures ahead of time." },
        { "Language", "The language of the menus." },
        { "Exit the game", "Saves the options and closes the game." },
        { "Seconds to pause for an Interrupt", "How long the game waits for you to answer a spell." },
        { "Interrupt my spells", "Also lets you answer your own spells." },
        { "Interrupt opponent's end of turn", "Lets you play before your opponent's turn ends." },
        { "Interrupt opponent's attack", "Before the attack. Auto: asks only when you can tap or hold back a creature." },
        { "Phase Skip Automation", "Passes the phases where you have nothing to do." },
        { "Automatic mana", "Taps your lands for you when you play a card." },
        { "Kicker Cost", "Pays the extra cost whenever you can, or asks you." },
        { "First Turn Player", "Who starts the duel." },
        { "Seconds the selected card stays big", "How long the large card stays on screen." },
        { "Closed hand", "Shows a part of your hand when it is closed, or hides it." },
        { "Hand direction", "Your open hand in a column or in a row." },
        { "Mana display", "How your mana is drawn." },
        { "Reverse left and right triggers", "Swaps \001 and \002 in duels: your hand and the next phase." },
        { "Stick moves a pointer", "In duels the stick moves a pointer, and the arrows go from card to card." },
        { "First-time tips", "Short tips the first time something happens." },
        { "Ability reminders", "Card texts explain words like flying." },
        { "Damage effects", "The screen reacts when a player takes a lot of damage." },
        { "Display InGame extra information", "Shows more details in duels." },
        { "Theme", "The pictures of the whole game." },
        { "Theme Style", "A variation of the theme." },
        { "Font", "Theme: the letters of the theme. Original, or Even: with regular spaces. Clear: simpler letters. Seen after saving." },
        { "Screen transitions", "Screens fade into each other." },
        { "Use the original loading bar", "Instead of the three dots." },
        { "Card images", "Without them cards show their text only." },
        { "Show Borders", "Draws the border of the cards." },
        { "All Black Borders", "White-bordered cards get a black border too." },
        { "Special card effects", "The shine of the special cards you earned." },
        { "Celebrate foils in packs", "Lights and a fanfare when a pack holds a foil." },
        { "Menu sounds", "Small sounds as you move through the menus, decks and cards." },
        { "Tilt cards up close", "In a binder, the stick tilts the card you look at." },
        { "Light on plain cards", "A soft reflection glides over the card you tilt." },
        { "Show one binder shelf at a time", "Larger binders, one shelf on the screen." },
        { "Moving binder shelves", "The shelf slides when you go up or down." },
        { "Pack opening animation", "Opens packs card by card. Without it you see all the cards at once." },
        { "Use classic pack animation", "Opens packs the way it used to be." },
        { "Show Tokens in Editor", "Lists the tokens with the cards." },
        { "Show Large Images in Grid Deck View", "Sharper cards in the deck editor. Slow on a PSP." },
        { "Profile", "Each player has their own cards, decks and money." },
        { "New Profile", "Starts a new collection. This one is kept." },
        { "Swap Select and Back", "Exchanges the buttons that choose and go back." },
        { "Load Defaults...", "All the buttons as they were at first." },
    };
}

//The languages are read during the fade that leads here
bool GameStateOptions::preloadStep()
{
    if (mPreload++ == 0)
        OptionLanguage languages("");
    return false;
}

void GameStateOptions::Start()
{
    mPreload = 0;
    mFonts = fontsWanted();
    newProfile = "";
    mAfterSave = 0;
    timer = 0;
    mState = SHOW_OPTIONS;
    JRenderer::GetInstance()->EnableVSync(true);

    WGuiList * list;
    optionsTabs = NEW WGuiTabMenu();

    list = NEW WGuiList("General");
    if (GameApp::HasMusic)
        list->Add(NEW WDecoEnum(NEW OptionInteger(Options::MUSICVOLUME, "Music volume", 100, 10, 100), OptionVolume::getInstance()));
    list->Add(NEW WDecoEnum(NEW OptionInteger(Options::SFXVOLUME, "SFX volume", 100, 10, 100), OptionVolume::getInstance()));
    addReversed(list, Options::NOMENUSOUNDS, "Menu sounds");
    if (options[Options::DIFFICULTY_MODE_UNLOCKED].number)
    {
        list->Add(NEW WDecoEnum(NEW OptionInteger(Options::DIFFICULTY, "Difficulty", 3, 1, 0), OptionDifficulty::getInstance()));
        list->Add(NEW WDecoEnum(NEW OptionInteger(Options::ECON_DIFFICULTY, "Economic Difficulty", Constants::ECON_EASY)));
    }
    list->Add(NEW WDecoEnum(NEW OptionInteger(Options::SORTINGDECKS, "Order of the decks", OptionDeckOrder::NB_ORDERS - 1, 1,
        OptionDeckOrder::LAST_USED, "", 0)));
    list->Add(NEW WDecoEnum(NEW OptionInteger(Options::SORTINGSETS, "Sort sets by", Constants::BY_DATE, 1,
        Constants::BY_NAME, "", Constants::BY_SECTOR))); // Now sets can be sorted by sector(orderindex) or name or release date.
    list->Add(NEW WDecoEnum(NEW OptionInteger(Options::MAX_GRADE, "Minimum Card Grade", Constants::GRADE_DANGEROUS, 1,
        Constants::GRADE_BORDERLINE, "", Constants::GRADE_SUPPORTED)));
    if (WResourceManager::Instance()->IsThreaded())
        list->Add(NEW OptionInteger(Options::CARDPREFETCHING, "Enable Prefetching"));
    WDecoConfirm * language = NEW WDecoConfirm(this, NEW OptionLanguage("Language"));
    language->confirm = "Use this Language";
    list->Add(language);
    addAction(list, "Exit the game", GameStateOptionsConst::kExitID);
    optionsTabs->Add(list);

    list = NEW WGuiList("Duel");
    list->Add(NEW OptionInteger(Options::INTERRUPT_SECONDS, "Seconds to pause for an Interrupt", 20, 1));
    list->Add(NEW OptionInteger(Options::INTERRUPTMYSPELLS, "Interrupt my spells"));
    list->Add(NEW WDecoEnum(NEW OptionInteger(Options::INTERRUPT_BEGINCOMBAT, "Interrupt opponent's attack", OptionAttackStop::NEVER),
        OptionAttackStop::getInstance()));
    list->Add(NEW OptionInteger(Options::INTERRUPT_SECONDMAIN, "Interrupt opponent's end of turn"));
    list->Add(NEW WDecoEnum(NEW OptionInteger(Options::ASPHASES, "Phase Skip Automation", Constants::ASKIP_FULL, 1,
        Constants::ASKIP_NONE, "", Constants::ASKIP_NONE)));
    addReversed(list, Options::DISABLEAUTOMANA, "Automatic mana");
    list->Add(NEW WDecoEnum(NEW OptionInteger(Options::KICKERPAYMENT, "Kicker Cost", Constants::KICKER_CHOICE, 1,
        Constants::KICKER_ALWAYS, "", Constants::KICKER_ALWAYS)));
    list->Add(NEW WDecoEnum(NEW OptionInteger(Options::FIRSTPLAYER, "First Turn Player", Constants::WHO_R, 1,
        Constants::WHO_P, "", Constants::WHO_P)));
    list->Add(NEW OptionInteger(Options::PREVIEW_SECONDS, "Seconds the selected card stays big", 60, 5, 0, "Always"));
    list->Add(NEW WDecoEnum(NEW OptionInteger(Options::CLOSEDHAND, "Closed hand", 1, 1, 0)));
    list->Add(NEW WDecoEnum(NEW OptionInteger(Options::HANDDIRECTION, "Hand direction", 1, 1, 0)));
    list->Add(NEW WDecoEnum(NEW OptionInteger(Options::MANADISPLAY, "Mana display", 3, 1, 0)));
    list->Add(NEW OptionInteger(Options::REVERSETRIGGERS, "Reverse left and right triggers"));
#ifdef PSP
    addReversed(list, Options::NODUELPOINTER, "Stick moves a pointer");
    addReversed(list, Options::NOGUIDANCE, "First-time tips");
    addReversed(list, Options::NOREMINDERS, "Ability reminders");
#endif
    addReversed(list, Options::DISABLEIMPACT, "Damage effects");
    addReversed(list, Options::NOCHALLENGELINE, "Show the challenge in a duel");
    list->Add(NEW OptionInteger(Options::OSD, "Display InGame extra information"));
    optionsTabs->Add(list);

    list = NEW WGuiList("Look");
    OptionThemeStyle * style = NEW OptionThemeStyle("Theme Style");
    WDecoConfirm * theme = NEW WDecoConfirm(this, NEW OptionTheme(style));
    theme->confirm = "Use this Theme";
    list->Add(theme);
    WDecoConfirm * themeStyle = NEW WDecoConfirm(this, style);
    themeStyle->confirm = "Use this Style";
    list->Add(themeStyle);
    list->Add(NEW WDecoEnum(NEW OptionInteger(Options::FONT, "Font", OptionFont::NB_FONTS - 1, 1, OptionFont::THEME)));
    addReversed(list, Options::TRANSITIONS, "Screen transitions");
    list->Add(NEW OptionInteger(Options::CLASSICLOADING, "Use the original loading bar"));
    addReversed(list, Options::DISABLECARDS, "Card images");
    list->Add(NEW OptionInteger(Options::SHOWBORDER, "Show Borders"));
    list->Add(NEW OptionInteger(Options::BLKBORDER, "All Black Borders"));
    addReversed(list, Options::NOFOILEFFECTS, "Special card effects");
    addReversed(list, Options::NOFOILPARTY, "Celebrate foils in packs");
    addReversed(list, Options::NOFOILPREVIEW, "Tilt cards up close");
    addReversed(list, Options::NOCARDGLARE, "Light on plain cards");
    list->Add(NEW OptionInteger(Options::SINGLESHELF, "Show one binder shelf at a time"));
    addReversed(list, Options::NOSHELFMOTION, "Moving binder shelves");
    addReversed(list, Options::SKIPPACKOPENING, "Pack opening animation");
    list->Add(NEW OptionInteger(Options::CLASSICPACKS, "Use classic pack animation"));
    list->Add(NEW OptionInteger(Options::SHOWTOKENS, "Show Tokens in Editor"));
    list->Add(NEW OptionInteger(Options::GDVLARGEIMAGE, "Show Large Images in Grid Deck View"));
    optionsTabs->Add(list);

    list = NEW WGuiList("Profile");
    WDecoConfirm * profile = NEW WDecoConfirm(this, NEW OptionProfile(mParent, this));
    profile->confirm = "Use this Profile";
    list->Add(profile);
    addAction(list, "New Profile", GameStateOptionsConst::kNewProfileID);
    list->Add(NEW WDecoCheat(NEW OptionInteger(Options::CHEATMODE, "Enable Cheat Mode")));
    list->Add(NEW WDecoCheat(NEW OptionInteger(Options::OPTIMIZE_HAND, "Optimize Starting Hand")));
    list->Add(NEW WDecoCheat(NEW OptionInteger(Options::CHEATMODEAIDECK, "Unlock All Ai Decks")));
    optionsTabs->Add(list);

#ifndef IOS
    optionsTabs->Add(NEW WGuiKeyBinder("Buttons", this));
#endif
    creditsTab = NEW WGuiList("Credits");
    creditsTab->failMsg = "";
    optionsTabs->Add(creditsTab);

    //What the button that goes back does not do: it saves, and returns to the main menu
    optionsMenu = NEW SimpleMenu(JGE::GetInstance(), WResourceManager::Instance(), -102, this, Fonts::MAIN_FONT, 50, 170, "Options");
    optionsMenu->Add(kCancelMenuID, "Continue");
    optionsMenu->Add(GameStateOptionsConst::kBackToMainMenuID, "Exit Without Saving");
    optionsMenu->Add(GameStateOptionsConst::kExitID, "Exit the game");

    optionsTabs->Entering(JGE_BTN_NONE);

#if !defined (PSP)
    GameApp::playMusic("Track3.mp3"); // Added music for options.
#endif
}

void GameStateOptions::End()
{
    JRenderer::GetInstance()->EnableVSync(false);
    SAFE_DELETE(optionsTabs);
    SAFE_DELETE(optionsMenu);
    kBgFile = ""; //Reset the chosen background.
}

void GameStateOptions::Update(float dt)
{
    if (optionsTabs->Current() == creditsTab)
        timer += dt * 10;
    else
        timer = 0;

    if (options.keypadActive())
    {
        options.keypadUpdate(dt);

        if (newProfile != "")
        {
            newProfile = options.keypadFinish();
            if (newProfile != "")
            {
                options[Options::ACTIVE_PROFILE] = newProfile;
                options.reloadProfile();
                optionsTabs->Reload();
            }
            newProfile = "";
        }
    }
    else
        switch (mState)
        {
        default:
        case SAVE:
            switch (optionsTabs->needsConfirm())
            {
            case WGuiBase::CONFIRM_CANCEL:
                mState = SHOW_OPTIONS;
                mAfterSave = 0;
                break;
            case WGuiBase::CONFIRM_OK:
                optionsTabs->save();
                if (mFonts != fontsWanted())
                    WResourceManager::Instance()->ReloadWFonts(); //the player chose another font
                JSoundSystem::GetInstance()->SetSfxVolume(options[Options::SFXVOLUME].number);
                JSoundSystem::GetInstance()->SetMusicVolume(options[Options::MUSICVOLUME].number);
                if (mAfterSave == GameStateOptionsConst::kExitID)
                    JGE::GetInstance()->End();
                else
                    mParent->DoTransition(TRANSITION_FADE, GAME_STATE_MENU);
                mAfterSave = 0;
                mState = SHOW_OPTIONS;
                GameStateMenu::refreshCredits();
                break;
            case WGuiBase::CONFIRM_NEED:
                optionsTabs->yieldFocus();
                break;
            }
            // Note : No break here : must continue to continue updating the menu elements.
        case SHOW_OPTIONS:
        {
            JGE* j = JGE::GetInstance();
            JButton key = JGE_BTN_NONE;
            int x, y;
            if (grabber)
            {
                LocalKeySym sym;
                if (LOCAL_KEY_NONE != (sym = j->ReadLocalKey()))
                    grabber->KeyPressed(sym);
            }
            else
                while ((key = JGE::GetInstance()->ReadButton()) || JGE::GetInstance()->GetLeftClickCoordinates(x,y))
                {
                    if (optionsTabs->CheckUserInput(key))
                        continue;
                    if (key == JGE_BTN_SEC || key == JGE_BTN_MENU)
                        MenuSound::play(key == JGE_BTN_SEC ? MenuSound::BACK : MenuSound::CHOOSE);
                    if (key == JGE_BTN_MENU)
                        mState = SHOW_OPTIONS_MENU;
                    else if (key == JGE_BTN_SEC && mState == SHOW_OPTIONS)
                        mState = SAVE; //the button that goes back: what was changed is kept
                }
            optionsTabs->Update(dt);
            break;
        }
        case SHOW_OPTIONS_MENU:
            optionsMenu->Update(dt);
            break;
        }
    if (mReload)
    {
        options.reloadProfile();
        Translator::EndInstance();
        Translator::GetInstance()->init();
        optionsTabs->Reload();
        mReload = false;
    }
}

void GameStateOptions::Render()
{
    //Erase
    JRenderer::GetInstance()->ClearScreen(ARGB(0,0,0,0));
#if !defined (PSP)
    //Now it's possibile to randomly use up to 10 background images for game settings (if random index is 0, it will be rendered the default "bgdeckeditor.jpg" image).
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
               kBgFile = "bgdeckeditor.jpg"; //Fallback to default background image for game settings.
               wpTex = NULL;
            }
        } else
            kBgFile = "bgdeckeditor.jpg"; //Fallback to default background image for game settings.
    }
    if(!wpTex)
        wpTex = WResourceManager::Instance()->RetrieveTexture(kBgFile);
    if (wpTex)
    {
        JQuadPtr wpQuad = WResourceManager::Instance()->RetrieveTempQuad(kBgFile);
        JRenderer::GetInstance()->RenderQuad(wpQuad.get(), 0, 0, 0, SCREEN_WIDTH_F / wpQuad->mWidth, SCREEN_HEIGHT_F / wpQuad->mHeight);
    }
#else
    MenuSheet::background();
#endif
    const char * const CreditsText[] = {
        "Wagic, The Homebrew?! by Wololo",
        "",
        "Updates, new cards, and more on the Wagic Discord",
        "Many thanks to the people who help this project",
        "",
        "",
        "Art:",
        "Ilya B, Julio, Jeck, J, Kaioshin, Lakeesha",
        "Check themeinfo.txt for the full credits of each theme!",
        "",
        "Dev Team:",
        "Abrasax, Almosthumane, Daddy32, DJardin, Dr.Solomat,",
        "J, Jeck, kevlahnota, Leungclj, linshier, Mootpoint,",
        "Mnguyen, Ph34rbot, Psyringe, Rolzad73, Salmelo, Superhiro,",
        "Vitty85, Wololo, Yeshua, Zethfox",
        "",
        "Music by Celestial Aeon Project, http://www.jamendo.com",
        "",
        "Deck Builders:",
        "Abrasax, AzureKnight, colarchon, Excessum, Hehotfarv,",
        "Jeremy, Jog1118, JonyAS, Lachaux, Link17, Muddobbers,",
        "Nakano, Niegen, Kaioshin, Psyringe, r1c47, Superhiro,",
        "Szei, Thanatos02, Vitty85, Whismer, Wololo",
        "",
        "Thanks also go to Dr.Watson, KF1, Luruz, Orine, Raphael,",
        "Sakya, Tacoghandi, Tyranid for their help.",
        "",
        "Thanks to everyone who contributes code/content on the forums!",
        "",
        "",
        "Source:",
        "http://code.google.com/p/wagic (2009-2013)",
        "https://github.com/WagicProject/wagic (2013- )",
        "",
        "Developed with the JGE++ Library",
        "SFX From www.soundsnap.com",
        "",
        "",
        "This work is not related to or endorsed by Wizards of the Coast, Inc",
        "",
        "Please support this project with donations at  Wagic Discord",
    };

    using namespace PanelLook;
    const bool credits = optionsTabs->Current() == creditsTab;
    const int size = sizeof(CreditsText) / sizeof(CreditsText[0]);
    MenuSheet::Hints hints;
    if (credits)
    {
        const float top = MenuSheet::kTop + 4, bottom = MenuSheet::kTop + MenuSheet::kHeight - 16, step = 18;
        SimpleMenu::RenderPanel(MenuSheet::kLeft, MenuSheet::kTop, SCREEN_WIDTH_F - 2 * MenuSheet::kLeft, MenuSheet::kHeight);
        const float first = top + 20 - timer;
        for (int i = 0; i < size; ++i)
        {
            const float at = first + step * i;
            if (at < top || at > bottom)
                continue;
            const int alpha = (int) (255 * MIN(1.0f, MIN(at - top, bottom - at) / 14)); //fades at both ends
            write(CreditsText[i], SCREEN_WIDTH_F / 2, at, 1.1f, white(alpha), JGETEXT_CENTER, 430);
        }
        if (first + step * size < top)
            timer = 0;
    }
    else
    {
        const float x = MenuSheet::kLeft + WGuiTabMenu::kListWidth + 8, width = SCREEN_WIDTH_F - MenuSheet::kLeft - x;
        SimpleMenu::RenderPanel(x, MenuSheet::kTop, width, MenuSheet::kHeight);
        WGuiList * list = static_cast<WGuiList*> (optionsTabs->Current());
        WGuiBase * item = list ? list->Current() : NULL;
        if (item)
        {
            string help;
            const string name = item->getDisplay();
            for (size_t i = 0; i < sizeof(kHelp) / sizeof(kHelp[0]); ++i)
                if (name == kHelp[i][0])
                    help = _(kHelp[i][1]);
            const float y = paragraph(help, x + 12, MenuSheet::kTop + 12, width - 24);
            list->renderInfo(x + 12, y + 10, width - 24);
            if (item->hasValues())
                hints.add(JGE_BTN_LEFT, "").add(JGE_BTN_RIGHT, _("Change"));
            else
                hints.add(JGE_BTN_OK, _("Choose"));
        }
    }
    hints.add(JGE_BTN_MENU, _("Menu"));
    hints.back(_("Save and go back"));

    optionsTabs->Render(); //last: what it asks is over everything

    if (mState == SHOW_OPTIONS_MENU)
        optionsMenu->Render();

    if (options.keypadActive())
        options.keypadRender();
}

void GameStateOptions::ButtonPressed(int controllerId, int controlId)
{
    //Exit menu?
    if (controllerId == -102)
        switch (controlId)
        {
        case GameStateOptionsConst::kSaveAndBackToMainMenuID:
            mState = SAVE;
            break;
            //Set Audio volume
        case GameStateOptionsConst::kBackToMainMenuID:
            mParent->DoTransition(TRANSITION_FADE, GAME_STATE_MENU);
            break;
        case GameStateOptionsConst::kExitID:
            mAfterSave = controlId; //what was changed here is kept
            mState = SAVE;
            break;
        case kCancelMenuID:
            mState = SHOW_OPTIONS;
            break;
        case GameStateOptionsConst::kNewProfileID:
            options.keypadStart("", &newProfile);
            options.keypadTitle("New Profile");
            break;
        case GameStateOptionsConst::kReloadID:
            mReload = true;
            break;
        }
    else
        optionsTabs->ButtonPressed(controllerId, controlId);
}
;

void GameStateOptions::GrabKeyboard(KeybGrabber* g)
{
    grabber = g;
}
void GameStateOptions::UngrabKeyboard(const KeybGrabber* g)
{
    if (g == grabber)
        grabber = NULL;
}
