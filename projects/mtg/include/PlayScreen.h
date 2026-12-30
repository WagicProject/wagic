#ifndef _PLAYSCREEN_H_
#define _PLAYSCREEN_H_

#include <JGui.h>
#include <string>
#include <vector>
#include "DeckMenu.h"
#include "DuelSetup.h"
#include "Challenges.h"
#include "Draft.h"

class GameApp;
class Rules;
class SimplePopup;

/** "Play": one screen with tabs, changed with L and R. The first one holds everything a duel needs (format, match, deck,
    opponent), filled in with what was chosen last: "Start duel" is under the cursor. Circle on a line opens its list,
    left and right change it in place. It lives in the main menu, so opening it loads no other screen. */
class PlayScreen: public JGuiListener
{
public:
    enum Result { STAY, BACK };

    explicit PlayScreen(GameApp * app);
    virtual ~PlayScreen();
    Result Update(float dt);
    void Render();
    virtual void ButtonPressed(int controllerId, int controlId);

    //The pictures of the two decks. They are loaded while the player is still in the main menu, one thing per call, and the screen
    //is only shown when they are there: nobody sees them come
    static void fetchAhead();
    static void forgetAhead(); //the decks may have changed, or the pictures are gone
    bool ready();

private:
    enum Tab { TAB_DUEL, TAB_FRIEND, TAB_STORY, TAB_CHALLENGES, TAB_DRAFT, TAB_LEARN, TAB_COUNT };
    enum Row { ROW_FORMAT, ROW_MATCH, ROW_DECK, ROW_OPPONENT, ROW_START, ROW_COUNT };
    struct Option
    {
        int id;
        string name, text, note;
        DeckMetaData * deck;
        Option(int id = 0, const string& name = "", const string& text = "", const string& note = "", DeckMetaData * deck = NULL) :
            id(id), name(name), text(text), note(note), deck(deck) {}
    };

    GameApp * mParent;
    JGE * mEngine;
    bool mLeaving; //another screen is on its way: this one stays as it is under the fade
    vector<int> mTabs;
    size_t mTab;
    int mCursor[TAB_COUNT];
    int mFirst; //the first line on screen, in a tab with a long list
    float mCursorY;

    vector<Option> mFormats, mMatches, mDecks, mOpponents; //the last two are made when they are needed
    size_t mFormat;
    int mMatch, mDeck, mOpponent; //the ids of what is chosen; mDeck 0: there is none
    bool mPremade;
    bool mSavedTournament;

    DeckMenu * mList; //the list of one of the lines, over the screen
    int mListRow;
    bool mPicked;
    int mPickedId;
    SimplePopup * mPopup;
    DeckPanel mPanel, mMine, mTheirs;
    ChallengeList mChallenges;
    struct OwnDeck
    {
        int id;
        bool fits[Challenge::LEVELS];
    };
    vector<OwnDeck> mOwnDecks;       //for the challenges: the decks for the classic format, the one used last first
    vector<int> mUnread;             //those that are still to be looked at, one per frame
    int mUse[Challenge::LEVELS];     //the deck for each challenge; 0: none fits
    bool mReadyMade;                 //the player has no deck: these are the ready-made ones
    vector<string> mStories; //the names of their folders
    Draft mDraft;                    //the one that was begun, if any
    bool mDraftRead, mGiveUp;        //mGiveUp: asked once, a second press does it
    int mCredits, mPackOf;           //the set whose pack is on screen
    string mPackPicture;
    float mPackWait;

    Tab tab() const { return (Tab) mTabs[mTab]; }
    Rules * rules() const;
    bool isTournament() const;
    bool isCommander() const;
    bool hasMatches() const;
    bool picksDecks() const;
    bool enabled(int row) const;

    void listFormats();
    void listStories();
    void formatChanged();
    void listMatches();
    const vector<Option>& decks();
    const vector<Option>& opponents();
    const vector<Option>& optionsOf(int row);
    DeckMetaData * ownDeck(int id) const { return ownDeck(id, isCommander()); }
    static DeckMetaData * ownDeck(int id, bool commander);
    DeckMetaData * opponentDeck(int id) const;
    string statsFile() const;
    void resolveDeck();
    void resolveOpponent();
    int idOf(int row) const;
    Option chosen(int row);
    void choose(int row, int id);
    void step(int row, int by);
    void openList(int row);
    void handlePick();
    void openDetails(DeckMetaData * deck);
    void openEditor();
    void openChallenges();
    void openDraft();
    void pickDraft();
    void readDecks(size_t howMany);
    void stepDeck(int level, int by);
    void swapChallenge(int level);
    void startChallenge(int level);
    DeckMetaData * challengeDeck(int id) const;
    void start();
    void leaveTo(int state);
    void startStory(const string& folder, const string& page = ""); //of campaigns

    int lines() const;
    Result updateDuel(int key);
    Result updateLines(int key);
    Result updateChallenges(int key);
    void renderHeader();
    void renderDuel();
    void renderSummary();
    void renderLines();
    void renderChallenges();
    void renderDraft();
    void renderSide(DeckPanel& panel, const Option& side, float center);
};

#endif
