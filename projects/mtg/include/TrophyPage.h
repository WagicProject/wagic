#ifndef _TROPHY_PAGE_H_
#define _TROPHY_PAGE_H_

#include <string>
#include <vector>
#include <JGE.h>
#include "ShelfMotion.h"

class PlayerData;

/**
 * The trophies, one of the tabs of the collection (GameStateBinders): plates on the shelf of the binders, twelve at a time.
 * Some are won once, in a duel (see Credits); the others count something the player has, and go from bronze to silver to gold.
 * One that is not won is grey, and tells how to win it.
 */
class TrophyPage
{
public:
    TrophyPage();
    //setsComplete, sets: the binders of the sets, counted by the shelf
    void open(PlayerData * player, int setsComplete, int sets);
    void leave(); //what was "new" has been seen
    void update(float dt, JButton key); //key: JGE_BTN_NONE if there was none
    void render(JQuad * background); //on the shelf of the binders, which is already drawn: this is its picture
    std::string footer() const;

    //The name of the trophy an award stands for, to announce it
    static std::string nameOf(const std::string& option);
    //What it opens, empty if that is nothing
    static std::string prizeOf(const std::string& option);

private:
    enum { kPerRow = 6, kPerPage = 2 * kPerRow };
    struct Plate
    {
        int metal; //0: not won, then bronze, silver and gold
        int have, next; //of what it counts; next is 0 if there is nothing left to win
        bool open; //what it gives is already there, though it was never won
        bool fresh;
        std::string date;
    };

    void count(PlayerData * player, int setsComplete, int sets);
    void renderPlate(int index, JQuad * art, JQuad * metal, float t, float offset);
    void renderText();

    std::vector<Plate> mPlates;
    int mSelected;
    float mRest; //since the cursor moved
    ShelfMotion mMotion;
    int mFrom; //where the cursor was before it went up or down
};

#endif
