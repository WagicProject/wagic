#ifndef _GAME_STATE_H_
#define _GAME_STATE_H_

#define FADING_SPEED        350.0f

class JGE;

#include <JSoundSystem.h>
#include <string>
#include <vector>
#include <iostream>
#include "DeckMetaData.h"
#include "DeckMenu.h"

using namespace std;

enum ENUM_GAME_STATE
{
    GAME_STATE_NONE = -1,
    GAME_STATE_MENU = 1,
    GAME_STATE_DUEL = 2,
    GAME_STATE_DECK_VIEWER = 3,
    GAME_STATE_SHOP = 4,
    GAME_STATE_OPTIONS = 5,
    //6 was the trophy room, now a tab of GAME_STATE_BINDERS
    GAME_STATE_STORY = 7,
    GAME_STATE_TRANSITION = 8,
    GAME_STATE_BINDERS = 9,
    GAME_STATE_FRIEND = 10,
    GAME_STATE_DRAFT = 11,
    GAME_STATE_MAX = 12,
};

enum ENUM_GS_TRANSITION
{
    TRANSITION_FADE = 0,
    TRANSITION_FADE_IN = 1,
    MAX_TRANSITION
};

class GameApp;
class SimpleMenu;
class Player;

class GameState
{
protected:
    GameApp* mParent;
    JGE* mEngine;
    string mStringID;

public:
    GameState(GameApp* parent, string id);
    virtual ~GameState(){}

    virtual void Create(){}
    virtual void Destroy(){}

    virtual void Start(){}
    virtual void End(){}
    //Called once per frame while the screen before this one fades out: loads one of the pictures this screen
    //needs at once (true: there are more). Without it they are all loaded after the fade, on a black screen
    virtual bool preloadStep() { return false; }

    virtual void OnScroll(int, int)
    {
    }

    virtual void Update(float dt) = 0;
    virtual void Render() = 0;

    string getStringID() {return mStringID;};

    // deck manipulation methods
    // 2010/09/15:
    // this was originally one method to do everything.  That has been split up into two distinct
    // methods since the original was building a menu and returning a value.  The first
    // creates the vector containing the deck information.  The second will render that information
    // it makes it easier to manipulate the deck information menus.

    // generate the Deck Meta Data and build the menu items of the menu given
    // Will display up to maxDecks if maxDecks is non 0, all decks in path otherwise and it will show or not commander decks according to the current game type or according to "showall" option (e.g. DeckEditorMenu)
    static vector<DeckMetaData *> fillDeckMenu(DeckMenu * _menu, const string& path, const string& smallDeckPrefix = "", Player * statsPlayer = NULL, int maxDecks = 0, GameType type = GAME_TYPE_CLASSIC, bool showall = false);

    // build a vector of decks with the information passsed in.
    static vector<DeckMetaData *> BuildDeckList(const string& path, const string& smallDeckPrefix = "", Player * statsPlayer = NULL, int maxDecks = 0, GameType type = GAME_TYPE_CLASSIC, bool showall = false);

    // the opponents, up to deck number maxDecks. statsFile: how the player's deck did against each of them
    static vector<DeckMetaData *> BuildOpponentList(const string& statsFile, int maxDecks, GameType type);

    // build menu items based on the vector<DeckMetaData *>
    static void renderDeckMenu(SimpleMenu * _menu, const vector<DeckMetaData *>& deckMetaDataList);

    // build menu items based on the vector<DeckMetaData *>
    static void renderDeckMenu(DeckMenu * _menu, const vector<DeckMetaData *>& deckMetaDataList);

private:
    static vector<DeckMetaData *> listDecks(const string& path, const string& smallDeckPrefix, bool opponents, const string& statsFile, int maxDecks, GameType type, bool showall);

};
bool sortByName(DeckMetaData * d1, DeckMetaData * d2);

#endif

