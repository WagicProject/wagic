#ifndef _DUELFACTS_H_
#define _DUELFACTS_H_

class GameObserver;
struct WEvent;

/** What happened in a duel so far, as far as the challenges want to know. The places are those of the players. */
struct DuelFacts
{
    int lowestLife[2];
    int biggestHit[2]; //the most damage this player dealt to the other one with one creature or spell
    int spells[2];     //instants and sorceries this player cast
    int kills[2];      //creatures of the other player that died
    bool counted;      //the challenges have been told already

    DuelFacts() { reset(); }
    void reset();
    void see(GameObserver * game, WEvent * event);
    void seeLife(GameObserver * game);
};

#endif
