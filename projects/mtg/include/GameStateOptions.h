#ifndef _GAME_STATE_OPTIONS_H_
#define _GAME_STATE_OPTIONS_H_

#include <JGE.h>
#include <JGui.h>
#include "GameState.h"

class GameApp;
class WGuiList;
class WGuiTabMenu;
class SimpleMenu;
class SimplePad;

struct KeybGrabber
{
    virtual void KeyPressed(LocalKeySym) = 0;
};

class GameStateOptions: public GameState, public JGuiListener
{
private:
    enum
    {
        SHOW_OPTIONS,
        SHOW_OPTIONS_MENU,
        SAVE
    };
    float timer;
    bool mReload;
    int mAfterSave; //where "Update the game" and "Exit the game" lead once the options are saved; 0: to the main menu
    KeybGrabber* grabber;

    void addAction(WGuiList * list, const string& name, int action);
    void addReversed(WGuiList * list, int option, const string& name);

public:
    SimpleMenu * optionsMenu;
    WGuiTabMenu * optionsTabs;
    WGuiList * creditsTab;
    int mState;

    GameStateOptions(GameApp* parent);
    virtual ~GameStateOptions();

    string mFonts; //the font and language the letters in memory are for
    int mPreload;
    virtual bool preloadStep();
    virtual void Start();
    virtual void End();
    virtual void Update(float dt);
    virtual void Render();
    virtual void GrabKeyboard(KeybGrabber*);
    virtual void UngrabKeyboard(const KeybGrabber*);
    void ButtonPressed(int controllerId, int ControlId);

    string newProfile;

};

#endif
