#ifndef _WINSTON_H_
#define _WINSTON_H_

#include <string>
#include <vector>

/**
 A Winston draft: two players, one stack of six shuffled packs and three small piles, all face down.

 In a turn a player looks at the first pile and takes it, or leaves it; then the second, then the third. A pile that is
 left gets one more card from the stack, one that is taken starts again with one. Who leaves all three takes the card on
 top of the stack, unseen. It ends when all the cards are gone.

 Both machines have the same stack and play the same moves, so all that travels is "take" or "leave"; and after a broken
 connection the longer list of moves is the right one: only one player can move at a time.
 */
class Winston
{
public:
    enum { PILES = 3, PACKS = 6, WINS = 2 }; //the match: who wins two duels first
    enum { TAKE = 'T', LEAVE = 'L' };

    struct Event //what was done last
    {
        int player; //-1: nothing yet
        int pile;   //-1: the card on top of the stack
        std::vector<int> cards;
        Event() : player(-1), pile(-1) {}
    };

    //Agreed on
    unsigned int id; //0: there is no draft
    std::string set;
    int first, seat; //who begins; which of the two sits here (0: the one who asked)
    std::string friendName;

    //Of this player only
    std::vector<int> deck;
    std::vector<int> lands; //six numbers, by colour
    bool pays;  //wants to keep the cards, and pays with the first move
    bool mine;  //the cards are theirs to keep
    int given;  //so many of them are in the collection already

    int wins[2]; //by seat

    Winston();
    bool begin(unsigned int newId, const std::string& setId, const std::vector<int>& cards, int firstPlayer, int mySeat);

    bool isOver() const { return id && turn < 0; } //all cards are taken
    bool isMyTurn() const { return turn == seat; }
    bool isDecided() const { return wins[0] >= WINS || wins[1] >= WINS; }
    int stackSize() const { return (int) (mCards.size() - mNext); }
    bool canLeave() const; //not the last pile when nothing is left to draw
    bool move(char what);
    const std::string& moves() const { return mMoves; }
    bool follow(const std::string& theirMoves); //false: the two do not belong together

    int turn; //0 or 1; -1: it is over
    int at;   //the pile that is looked at
    std::vector<int> piles[PILES], picks[2];
    Event last[2]; //of each player

    std::string text() const;
    bool read(const std::string& text); //false, and no draft, if it is damaged

private:
    std::vector<int> mCards;
    size_t mNext; //the top of the stack
    std::string mMoves;

    int draw();
    int pileAfter(int pile) const; //the next one with cards, -1 if there is none
    void endTurn();
};

#endif
