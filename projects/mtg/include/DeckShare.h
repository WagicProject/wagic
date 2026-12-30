#ifndef _DECK_SHARE_H_
#define _DECK_SHARE_H_

#include <string>
#include <vector>

class MTGDeck;
class WSrcDeck;

/**
 * Decks as plain lists of cards, "4 Lightning Bolt", the way deck sites and other games write them.
 * They are .txt files in the folder decks of User: to give a deck to somebody, or to bring one from a computer.
 * A deck made from a list only gets cards the player owns; the others are named in its description.
 */
namespace DeckShare
{
    struct Result
    {
        int deckId; //0: nothing was made
        int found, wanted;
        std::string name;
        Result() : deckId(0), found(0), wanted(0) {}
    };

    std::string folder(); //as the player finds it
    std::vector<std::string> lists(); //the names, without .txt
    bool write(const std::string& name, WSrcDeck * deck, WSrcDeck * sideboard, WSrcDeck * commander, std::string& file);
    Result read(const std::string& list, MTGDeck * collection); //makes the next deck of the player
}

#endif
