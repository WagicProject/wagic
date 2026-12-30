#ifndef _MENUSOUND_H_
#define _MENUSOUND_H_

/** The small sounds of the menus: the cursor moves, a tab turns, a card goes into the deck. All of them are in one place, so that the
    same thing sounds the same on every screen. Options > General > "Menu sounds" turns them off */
namespace MenuSound
{
    enum Kind
    {
        ICON,    //the cursor goes to another icon of the main menu
        MOVE,    //to another line, or another thing on the screen
        CHOOSE,
        BACK,
        TAB,     //another page of the same screen
        CHANGE,  //a value
        DENIED,  //that can't be done now
        CARD,    //the next card, or the next deck
        ADD,     //a card into the deck
        REMOVE,  //and out of it
        OPEN,    //a binder
        CLOSE,
        COUNT
    };

    void play(Kind kind);
    //Only if something moved
    inline void moved(int before, int now, Kind kind = MOVE) { if (before != now) play(kind); }
    void listen(); //to the lists of JGE, which know nothing of these sounds
}

#endif
