/*
 *  Wagic, The Homebrew ?! is licensed under the BSD license
 *  See LICENSE in the Folder's root
 *  http://wololo.net/wagic/
 */

#ifndef _GAMEAPP_H_
#define _GAMEAPP_H_

#include <JApp.h>
#include <JGE.h>
#include <JSprite.h>
#include <JLBFont.h>
#include <hge/hgeparticle.h>
#include "WResourceManager.h"

#include "GameState.h"
#include "DuelSetup.h"

#include "MTGDeck.h"
#include "MTGCard.h"
#include "MTGGameZones.h"

#ifdef NETWORK_SUPPORT
#include "JNetwork.h"
#endif //NETWORK_SUPPORT
#include "GameObserver.h"

#include "Wagic_Version.h"
class Rules;
class MTGAllCards;
class TransitionBase;

class GameApp: public JApp
{

private:
#ifdef DEBUG
    int nbUpdates;
    float totalFPS;
#endif
    bool mShowDebugInfo;
    int mScreenShotCount;

    GameState* mCurrentState;
    GameState* mNextState;
    GameState* mGameStates[GAME_STATE_MAX];
public:

    GameType gameType;
    string story; //the campaign to play, by the name of its folder (Play > Story)
    string storyPage; //where it begins; empty: where it was left, or at its first page
    bool storyAlone; //only this one page, and then it is over
    DuelSetup duelSetup;
    string draftSet; //a draft to begin with this set (Play > Draft); empty: the one that was saved goes on
    //Which menu opens when the main menu comes back: the one the player left, one step back from where they were
    enum MenuPlace { MENU_PLACE_MAIN, MENU_PLACE_PLAY, MENU_PLACE_FIRST_DECK };
    MenuPlace menuPlace;
    Rules * rules;
#ifdef NETWORK_SUPPORT
    string mServerAddress;
    JNetwork* mpNetwork;
#endif //NETWORK_SUPPORT

    GameApp();
    virtual ~GameApp();

    virtual void Create();
    virtual void Destroy();
    virtual void Update();
    virtual void Render();
    virtual void Pause();
    virtual void Resume();

    virtual void OnScroll(int inXVelocity, int inYVelocity);

    void LoadGameStates();
    void SetNextState(int state);
    void SetCurrentState(GameState * state);
    void DoTransition(int trans, int tostate, float dur = -1, bool animonly = false);
    void DoAnimation(int trans, float dur = -1);
    static hgeParticleSystem * Particles[6];
    static bool HasMusic;
    static string systemError;
    static int mycredits;
    static JMusic* music;
    static string currentMusicFile;
    static void playMusic(string filename = "", bool loop = true);
    static void stopMusic();
    static void pauseMusic();
    static void resumeMusic();
    static PlayerType players[2];

};

extern vector<JQuadPtr> manaIcons;

#endif
