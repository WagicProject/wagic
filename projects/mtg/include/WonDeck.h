#ifndef _WONDECK_H_
#define _WONDECK_H_

#include <string>

class PlayerData;

//The player gets a copy of the deck of a beaten opponent: its cards go to the collection, and it stands in the list of the
//player's decks. All is saved. How many cards it has; 0: it could not be saved, and nothing was changed.
//Of a card that the player only has from other sets, that printing is taken: otherwise it is in the lists twice
int giveCopyOf(const std::string& opponentFile, PlayerData * player);

#endif
