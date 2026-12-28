/*
 A class for menus with a fixed layout
 */
#ifndef _DeckMenu_H_
#define _DeckMenu_H_

#include <string>
#include <map>
#include "WFont.h"
#include "hge/hgeparticle.h"
#include "DeckMetaData.h"
#include "InteractiveButton.h"
#include "CoverArt.h"

/** What the menus show of a deck, on the right: its box or portrait, its name, how it did, its colours, a text */
class DeckPanel
{
public:
    explicit DeckPanel(CoverArt::Copies copies = CoverArt::KEPT) : mRest(0), mAge(0), mDeck(NULL), mArt(false, copies) {}
    void update(bool same, float dt); //same: the cursor is still on the same deck
    void render(DeckMetaData * deck, const string& name, const string& text, bool boxes);
    void picture(DeckMetaData * deck, float x, float y, bool boxes);
    //Loads what picture() shows, and it does not wait for the cursor to rest then. False: the art on the box is still on its way
    bool fetch(DeckMetaData * deck, bool boxes);

private:
    JQuadPtr portrait(DeckMetaData * deck);
    float mRest;  //for how long the cursor has been on this deck
    float mAge;   //and its picture on screen
    DeckMetaData * mDeck; //whose portrait mFile is
    string mFile;
    CoverArt mArt; //the pictures on the boxes
};

class DeckMenu: public JGuiController
{
private:
    InteractiveButton *dismissButton;
    
protected:

    float mX, mY;
    bool menuInitialized;

    int fontId;
    string title;
    string displayTitle;
    WFont * mFont;

    int maxItems, startId;

    float selectionY;
    float timeOpen;


    void initMenuItems();
    string getDescription();
    string getMetaInformation();
    DeckMetaData *mSelectedDeck;
    bool mShowDetailsScreen;
    bool mAlwaysShowDetailsButton;
    bool mClosed;
    bool isOpponent;
    string mOrderHint; //the order of the list, shown next to the button that changes it; empty: no such button
    int mOrderButtonId;
    DeckPanel mPanel;
    string mSubtitle;
    void renderSheet();
    virtual void renderMore(float) {} //under the text of an entry that is not a deck, from this height on
    bool mShowBoxes;           //each deck of the list has a deck box, drawn on the right
    int mPersonalizeId;        //what the listener gets when Square is pressed on a deck; 0: no such button
    std::map<int, string> mNotes; //entries that are not decks can have a few short lines in the box of the deck statistics

public:
    bool mAutoTranslate;
    float mSelectionTargetY;
    
    int getSelectedDeckId() const 
    {
        return mSelectedDeck->getDeckId();
    }
    
    void selectDeck(int deckId, bool isAi);
    void selectRandomDeck(bool isAi);
    void pointAt(int entry); //the cursor goes to that entry of the list
    
    //used for detailed info button

    DeckMenu(int id, JGuiListener* listener, int fontId, const string _title = "", const int& startIndex = 0, bool alwaysShowDetailsButton = false, bool chooseOpponent = false);
    ~DeckMenu();

    DeckMetaData * getSelectedDeck();
    void enableDisplayDetailsOverride();
    bool showDetailsScreen();
    
    virtual bool isClosed() const { return mClosed; }

    virtual void Render();
    virtual void Update(float dt);
    virtual bool CheckUserInput(JButton key);
    //Square changes the order of the list: the listener gets buttonId, and "hint" says which order it is now
    void setOrderButton(const string& hint, int buttonId);
    //Puts the cursor on a deck of the list
    bool focusOnDeck(int deckId);
    //A few words at the top right
    void setSubtitle(const string& text) { mSubtitle = text; }
    //The player's own decks: each one has a box, shown on the right. With an id, Square opens "Personalize" for the deck under the
    //cursor: that is for the deck editor; where a deck is picked for a duel the box is only shown
    void showDeckBoxes(int personalizeId = 0);
    //A few short lines for an entry that is not a deck, shown at the top right, where a deck has its statistics
    void setNote(int id, const string& note) { mNotes[id] = note; }
    using JGuiController::Add;
    virtual void Add(int id, const string& Text, const string& desc = "", bool forceFocus = false, DeckMetaData *deckMetaData = NULL);
    virtual void Close();
    //What is said about an entry: in the language of the player, when there is such a text
    static string describe(const string& name, const string& desc, DeckMetaData * deck);
};

#endif
