#include "PrecompiledHeader.h"

#include "GameStateStory.h"
#include "StoryFlow.h"
#include "SimpleMenu.h"
#include "GameApp.h"
#include "WelcomeScreen.h"
#include <dirent.h>

GameStateStory::GameStateStory(GameApp* parent) :
    GameState(parent, "story")
{
    flow = NULL;
    menu = NULL;
}

GameStateStory::~GameStateStory()
{
    End();
}

vector<string> GameStateStory::stories()
{
    const string root = "campaigns/";
    vector<string> result;
    vector<string> subFolders = JFileSystem::GetInstance()->scanfolder(root);
    for (size_t i = 0; i < subFolders.size(); ++i)
    {
        string subfolder = ensureFolder(subFolders[i]);
        if (subfolder == "Learn to play/") continue; //it has a place of its own: Play > Learn
        if (FileExists(root + subfolder + "story.xml"))
        {
            subfolder.resize(subfolder.length() - 1); //remove trailing slash
            result.push_back(subfolder);
        }
    }
    return result;
}

void GameStateStory::Start()
{
    menu = NULL;
    flow = mParent->story.size() ? NEW StoryFlow(mParent->story) : NULL;
    if (flow && flow->currentPageId.empty())
        SAFE_DELETE(flow); //its file could not be read: there is nothing to show
    if (!flow)
        leave();
    else if (mParent->storyPage.size())
        flow->loadPageId(mParent->storyPage);
}

//campaigns/Learn to play: the mini duels that teach the game
bool GameStateStory::isLesson() const
{
    return flow && flow->folder == "Learn to play";
}

//Back to the list of stories. After the very first lessons the new player chooses a deck
void GameStateStory::leave()
{
    mParent->menuPlace = WelcomeScreen::isWanted() ? GameApp::MENU_PLACE_FIRST_DECK : GameApp::MENU_PLACE_PLAY;
    mParent->DoTransition(TRANSITION_FADE, GAME_STATE_MENU);
}

void GameStateStory::Update(float dt)
{
    if (!menu && mEngine->GetButtonClick(JGE_BTN_MENU))
    {
        while (mEngine->ReadButton()) {} //this press opens the menu: it must not close it too
        menu = NEW SimpleMenu(JGE::GetInstance(), WResourceManager::Instance(), 100, this, Fonts::MENU_FONT, SCREEN_WIDTH / 2 - 100, 25, "Pause");
        menu->Add(kCancelMenuID, "Continue");
        menu->Add(0, string(isLesson() ? "Leave the lesson" : "Leave the story"));
    }
    if (menu)
    {
        menu->Update(dt);
        if (menu->isClosed())
            SAFE_DELETE(menu);
        return; //the buttons are for the menu, and not for the story behind it
    }
    if (flow)
    {
        if (flow->currentPageId == "End")
        {
            if (mEngine->GetButtonClick(JGE_BTN_OK) || mEngine->GetButtonClick(JGE_BTN_SEC))
            {
                leave();
            }
        }
        flow->Update(dt);
        if (isLesson() && (flow->currentPageId == "End" || (mParent->storyAlone && flow->currentPageId != mParent->storyPage)))
        {
            SAFE_DELETE(flow); //a lesson has said all there is to say
            leave();
        }
    }
}

void GameStateStory::Render()
{
    if (flow)
        flow->Render();
    if (menu)
        menu->Render();
}

void GameStateStory::End()
{
    SAFE_DELETE(flow);
    SAFE_DELETE(menu);
}

void GameStateStory::ButtonPressed(int, int controlId)
{
    menu->Close();
    if (controlId != kCancelMenuID)
        leave();
}

void GameStateStory::OnScroll(int, int inYVelocity)
{
    if (abs(inYVelocity) > 300)
    {
        bool flickUpwards = (inYVelocity < 0);
        int velocity = (inYVelocity < 0) ? (-1 * inYVelocity) : inYVelocity;
        while(velocity > 0)
        {
            mEngine->HoldKey_NoRepeat(flickUpwards ? JGE_BTN_DOWN : JGE_BTN_UP);
            velocity -= 100;
        }
    }
}
