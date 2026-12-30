#ifndef _WELCOMESCREEN_H_
#define _WELCOMESCREEN_H_

#include <JGE.h>
#include <string>

class GameApp;

/** What a new player sees before any menu: "Have you played Magic before?", which leads to the mini duels
    (campaigns/Learn to play), and then the choice of the first deck, which leads to the first real duel.
    It lives in the main menu, and comes until a deck was chosen (Options::INTRODUE). */
class WelcomeScreen
{
public:
    enum Page { QUESTION, DECKS };

    static bool isWanted(); //a new profile, without a deck
    WelcomeScreen(GameApp * app, Page page);
    void Update(float dt);
    void Render();

private:
    int count() const;
    void choose();
    void learn(const std::string& page, bool alone);
    bool takeDeck(const std::string& name); //false: the memory card did not take it
    void leaveTo(int state);

    GameApp * mParent;
    Page mPage;
    int mCursor;
    float mCursorY;
    float mTime;
    bool mLeaving;
};

#endif
