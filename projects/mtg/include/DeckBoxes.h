#ifndef _DECKBOXES_H_
#define _DECKBOXES_H_

#include <string>
#include <vector>
#include "CoverArt.h"

class DeckMetaData;

/** How a deck is dressed: which box, its colour, and the card whose picture is on it */
struct DeckLook
{
    int box;    //-1: automatic
    int colour; //-1: automatic
    int card;   //0: automatic
    DeckLook() : box(-1), colour(-1), card(0) {}
    bool operator==(const DeckLook& other) const { return box == other.box && colour == other.colour && card == other.card; }
};

/** The deck boxes, and the one each of the player's decks has.
    The choices are in deck_boxes.txt of the profile, one line per deck: its number, a space, and
        deckbox_<box>[_<colour>].png[|<card>]
    without a space in it. A deck without a line is automatic. */
namespace DeckBoxes
{
    enum { LEATHER, PAINTED, OPEN, FULL, BOXES };
    enum { GOLD = 5, STEEL = 6, COLOURS = 8 };

    const char * boxName(int box);
    const char * colourName(int colour);
    inline bool hasColour(int box) { return box != FULL; }
    inline bool hasPicture(int box) { return box != LEATHER; }

    void load(); //reads the choices again, and forgets what is known of the decks
    DeckLook chosen(int deckId);
    void choose(int deckId, const DeckLook& look);
    void forget(int deckId, bool deleted); //a new deck gets this number; or the deck is gone, and those after it move down a number

    std::vector<int> cardsOf(const std::string& deckFile);
    std::string coloursOf(const std::vector<int>& cards); //as the statistics write them: a 0 or 1 per colour
    int colourFor(const std::vector<int>& cards);         //one colour, gold for several, steel for none
    std::vector<int> pictures(const std::vector<int>& cards); //each card once, the rarest creature first: that one is the automatic picture

    DeckLook lookOf(DeckMetaData * deck); //with what is automatic filled in
    //The box, 128 high for every 100 it is wide. "ask": the art may be loaded
    void render(const DeckLook& look, float x, float y, float height, CoverArt& art, bool ask, bool small = false);
    bool fetch(const DeckLook& look, float height, CoverArt& art); //loads what render shows. True: there is nothing more to wait for
}

#endif
