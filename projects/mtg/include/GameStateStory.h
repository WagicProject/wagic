#ifndef _GAME_STATE_STORY_H_
#define _GAME_STATE_STORY_H_

#include "GameState.h"
#include <JGui.h>

class StoryFlow;
class SimpleMenu;

class GameStateStory: public GameState, public JGuiListener
{
private:
    StoryFlow * flow;
    SimpleMenu * menu;
    void leave();
    bool isLesson() const;
public:
    GameStateStory(GameApp* parent);
    ~GameStateStory();
    static vector<string> stories(); //the folders of the campaigns there are
    void Start();
    void End();
    void Update(float dt);
    void Render();
    void ButtonPressed(int controllerId, int controlId);
    void OnScroll(int inXVelocity, int inYVelocity);
};

#endif
