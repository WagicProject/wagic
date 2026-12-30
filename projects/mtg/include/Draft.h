#ifndef _DRAFT_H_
#define _DRAFT_H_

#include <map>
#include <string>
#include <vector>

class MTGCard;
class MTGDeck;

/** The deck of one seat: its cards, and how many basic lands of each colour (index: Constants::MTG_COLOR_...) */
struct DraftDeck
{
    enum { SIZE = 40 };
    std::vector<int> cards;
    int lands[6];
    DraftDeck();
    int landCount() const;
    int size() const { return (int) cards.size() + landCount(); }
};

/** How a computer player drafts: what a card is worth to it, when it settles on two colours, and the deck it makes.
    The numbers were tuned with automatic duels between drafted decks */
class DraftBrain
{
public:
    int removal, creature, evasion, rarity; //percent of what these are worth
    int settle;     //how strongly the colours of the cards taken so far pull
    int settledAt;  //after this many picks other colours are hardly taken at all
    int creatures;  //wanted in a deck
    int lands;      //in a deck of ordinary cost
    int taste;      //how much the players differ
    int curve;      //how much a deck avoids having too many cards of one cost
    int learned;    //percent of what the automatic duels said about a card

    DraftBrain();
    void read(const std::string& text); //"lands=16,creatures=15"

    int score(MTGCard * card) const;
    size_t pick(const std::vector<int>& pack, const std::vector<int>& taken, unsigned int player) const;
    DraftDeck build(const std::vector<int>& pool, int * strength = NULL) const;

    static bool isCreature(MTGCard * card);
    static bool isRemoval(MTGCard * card);
    static bool fits(MTGCard * card, int one, int two); //can be cast with lands of these two colours

private:
    mutable std::map<int, int> mScores;
};

/** A draft: one player and seven computer players, three packs each, then a deck and three duels.
    Seat 0 is the player. Saved after every pick */
class Draft
{
public:
    enum { SEATS = 8, ROUNDS = 3, PACK = 15, DUELS = 3, MAX_COPIES = 99 };
    enum Stage { NONE, PICKING, BUILDING, DUELLING, FINISHED };

    struct Set
    {
        const char * id;
        const char * note;
    };
    static const Set kSets[];
    static const int kSetCount;

    Stage stage;
    std::string set;
    int round, pick;
    std::vector<int> packs[SEATS], picks[SEATS];
    DraftDeck deck;
    int foes[DUELS];       //the seats of the three opponents, the weakest first
    int results[DUELS];    //0: not played, 1: won, -1: lost
    bool kept;             //the cards are in the collection
    int foils[SEATS];      //the card of each pack that is a foil, 0: none. It goes round with the pack
    std::vector<int> foilPicks; //the foils the player took
    int opened;            //how many of the three packs the player has torn open
    int prizes;            //packs that are still to be opened
    DraftBrain brain;
    const DraftBrain * seatBrain[2]; //to compare two ways to draft: of seats 0 to 3, and 4 to 7. Usually NULL

    Draft();
    bool start(const std::string& setId, unsigned int seed);
    //The player takes a card; the others take theirs, and the packs move on
    void take(size_t index);
    size_t advice() const { return brainOf(0).pick(packs[0], picks[0], 0); }
    //The pack that comes after this one, whatever the player takes; empty after the last
    std::vector<int> nextPack();

    void autoBuild();
    void chooseFoes();
    int duel() const;      //the next one: 0 to 2, DUELS when all were played
    int wins() const;
    std::string foeName(int seat) const;
    std::string foeAvatar(int seat) const;

    std::vector<int> makePack();
    std::vector<int> makeStack(const std::string& setId, unsigned int seed, int count); //that many packs, shuffled together; empty if the set can't be drafted
    int basicLand(int color); //of this set, or of another one if it has none
    MTGDeck * makeDeck(const DraftDeck& from, const std::string& name);

    bool load(const std::string& file);
    bool save(const std::string& file) const;
    static void remove(const std::string& file);

private:
    std::vector<int> mPool[4]; //the cards of the set: common, uncommon, rare, mythic
    int mBasics[6];
    std::string mPooled;
    unsigned int mSeed, mState;
    size_t mChoice[SEATS];
    bool mChosen;
    std::vector<int> mNext[SEATS];
    int mNextFoils[SEATS];
    bool mDealt;

    unsigned int random(unsigned int below);
    void readSet();
    void deal(std::vector<int> * to, int * foil);
    void chooseOthers();
    const DraftBrain& brainOf(int seat) const { return seatBrain[seat / 4] ? *seatBrain[seat / 4] : brain; }
    int from() const; //the seat the next pack of the player comes from
};

#endif
