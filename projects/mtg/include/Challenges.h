#ifndef _CHALLENGES_H_
#define _CHALLENGES_H_

#include <map>
#include <string>
#include <vector>
using namespace std;

class GameObserver;
class MTGDeck;

/** What the player's cards (or one deck) can do: a challenge is only given if they have the cards for it */
struct CardFacts
{
    enum { MAX_HIT = 10 };
    int cards;               //without lands. At most four of a name count
    int colorless;
    int mono[6];             //cards of this colour and no other
    int creatures[6];        //the creatures among them
    int commons[6];
    int notCommon;           //cards that are not common, and not basic lands
    int spells;              //instants and sorceries
    int power[MAX_HIT + 1];  //creatures with at least this power
    map<string, vector<int> > tribes; //creatures of this type, by colour; [0]: all of them

    explicit CardFacts(MTGDeck * deck, bool withTribes = true);
    int inTwoColors(const int * counts) const; //of the two best colours together
};

struct Challenge
{
    enum Level { EASY, MEDIUM, HARD, LEVELS };
    enum Kind { SPEED, SAFE, HIT, COLOR, COMMONS, TRIBE, SPELLS, KILLS, KINDS };
    enum State { OPEN, READY, MISSED, WON }; //READY: now only the duel has to be won

    int level, kind;
    int opponent; //the number of the computer's deck; 0: anyone
    int goal;
    string what;  //the number of the colour, or the kind of creature
    int done;     //SPELLS and KILLS go on from duel to duel
    int tries;

    Challenge() : level(EASY), kind(SPEED), opponent(0), goal(0), done(0), tries(0) {}
    string levelName() const;
    string text() const; //the whole challenge, in one sentence
    string hint() const; //what may not be clear from it
    int reward() const;
    bool counts() const { return kind == SPELLS || kind == KILLS; }
    bool needsDeck() const { return kind == COLOR || kind == COMMONS || kind == TRIBE; }
    bool fits(const string& deckFile) const;
    int counted(GameObserver * game) const;
    State state(GameObserver * game) const;
    string progress(GameObserver * game) const;
    string result(GameObserver * game, bool won) const; //why it was not won
};

/** The three challenges, one of each level. They stay until they are won or swapped. */
class ChallengeList
{
public:
    Challenge all[Challenge::LEVELS];

    ChallengeList();
    bool complete() const; //false: some have to be made first
    void fill(const CardFacts& cards);
    void swap(int level, const CardFacts& cards);
    void save() const;

    //a duel: which of them can be won in it
    void begin(const string& deckFile, int opponent);
    bool plays(int level) const { return mPlays[level]; }
    int shown(GameObserver * game) const; //the one to show during the duel; -1: none
    bool canRetry() const; //one of them is about this opponent
    vector<Challenge> finish(GameObserver * game, bool won); //returns those that were won. Their places are empty then

private:
    bool mPlays[Challenge::LEVELS];
    void make(int level, const CardFacts& cards, const Challenge * notThis = 0);
    bool isTaken(int level, const Challenge& made, bool sameOpponent) const;
};

#endif
