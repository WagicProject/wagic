#ifndef _BINDERS_H_
#define _BINDERS_H_

#include <string>
#include <vector>

using std::string;
using std::vector;

/**
 * What the player keeps about their binders, in the file binders.dat of their profile:
 * the binders they made themselves, the sets whose completion was already rewarded,
 * and the cards they got since they last looked at them.
 * The binders of the sets are not stored: they are the collection, seen set by set.
 */
struct Binder
{
    string name;
    int color;
    int picture; //the card on the cover, 0: the first one
    vector<int> cards; //ids, in the order of the pockets

    Binder() : color(0), picture(0) {}
    int pictureId() const { return picture ? picture : cards.empty() ? 0 : cards[0]; }
    bool has(int cardId) const;
    void toggle(int cardId);
};

class BinderData
{
public:
    static const size_t kMaxBinders = 12;
    static const size_t kMaxNameLength = 14;

    vector<Binder> binders;
    vector<string> paidSets; //short names of the sets: their numbers change when sets are added
    vector<int> newCards;
    int look; //which of the looks of the binders the player chose

    BinderData() : look(1) {}
    void load();
    void save() const;

    bool isPaid(const string& set) const;
    bool isNew(int cardId) const;
    bool clearNew(int cardId); //true if it was new

    //What was typed, as a name can be: no '=', and not too long. Empty: it is none
    static string properName(const string& typed);
    //The credits given for completing a set of that many cards
    static int rewardFor(int cardsInSet);
    //Called when the player gets cards they did not have
    static void noteNewCards(const vector<int>& cardIds);
};

#endif
