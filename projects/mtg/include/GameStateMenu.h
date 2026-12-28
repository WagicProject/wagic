#ifndef _GAME_STATE_MENU_H_
#define _GAME_STATE_MENU_H_

#include "Surprises.h"
#include <JGui.h>
#include <JFileSystem.h>
#include <dirent.h>
#include "GameState.h"
#include "SimpleMenu.h"
#include "MTGDeck.h"

class PlayScreen;
class WelcomeScreen;

class GameStateMenu: public GameState, public JGuiListener
{
private:
    PlayScreen * playScreen; //"Play"
    int mPlayWaits; //since when it waits for its pictures, behind the main menu; 0: it does not
    WelcomeScreen * welcome; //what a new player sees first
    void openPlayScreen();
    void readAhead();
    JGuiController* mGuiController;
    SimpleMenu* subMenuController;
    SimpleMenu* gameTypeMenu;
    bool hasChosenGameType;
    JQuadPtr mIcons[10];
    JTexture * bgTexture;
    JQuadPtr mBg;
    JTexture * splashTex;
    float mCreditsYPos;
    int currentState;
    int mVolume;
    vector<string> langs;
    vector<string> primitives;

    size_t mCurrentSetFolderIndex;
    string mCurrentSetName;
    string mCurrentSetFileName;
    vector<string> setFolders;

    string wallpaper;
    int primitivesLoadCounter;
    CardFileReader cardFile;

    int mReadConf;
    float timeIndex;

    void setLang(int id);
    string getLang(string s);
    void loadLangMenu();
    bool langChoices;
    void runTest(); //!!
    void listPrimitives();
    bool loadNextSets();
    void ensureMGuiController(); //creates the MGuiController if it doesn't exist
    string loadRandomWallpaper(); //loads a list of string of textures that can be randolmy shown on the loading screen

    Lost mLost;
    float mQuiet;
public:

    GameStateMenu(GameApp* parent);
    virtual ~GameStateMenu();
    virtual void Create();
    virtual void Destroy();
    virtual void Start();
    virtual void End();
    virtual void Update(float dt);
    virtual void Render();
    virtual void ButtonPressed(int controllerId, int controlId);

    int nextSetFolder(const string & root, const string & file); // Retrieves the next directory to have matching file
    void createUsersFirstDeck(int setId);
    static void refreshCredits();
    virtual ostream& toString(ostream& out) const;

    enum
    {
        MENU_CARD_PURCHASE = 2,
        MENU_DECK_SELECTION = 10,
        MENU_DECK_BUILDER = 11,
        MENU_FIRST_DUEL_SUBMENU = 102,
        MENU_LANGUAGE_SELECTION = 103,
    };
};

#endif
