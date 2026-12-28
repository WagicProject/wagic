#ifndef _CARDREFS_H_
#define _CARDREFS_H_

#include <set>
#include <vector>

class ActionElement;
class GameObserver;
class ManaCost;
class MTGCardInstance;
class MTGGameZone;
class Targetable;
class TargetChooser;

/*
 A card that changes zone is copied; the old copy stays behind the new one ("previous") and is deleted when a turn begins.
 An aura, an ability or a target chooser may still point at that old copy then, and used to read memory that was gone:
 wrong effects at best, a crash at worst. CardRefs finds the old copies that something still points at; they are kept
 ("pinned") until nothing does.
 A pointer is only followed once it is known to lead to a card that exists.
*/
class CardRefs
{
public:
    //marks, for all the old copies of a game that may be deleted now, whether something points at them
    static void pin(GameObserver* game);

    void add(const Targetable* card);
    void add(TargetChooser* chooser);
    void add(ActionElement* ability);
    void add(ManaCost* cost); //the cards chosen to pay it

private:
    struct Old
    {
        const Targetable* key;
        MTGCardInstance* card;
        bool operator<(const Old& other) const { return key < other.key; }
    };
    std::vector<Old> old; //what may be deleted, sorted
    std::vector<MTGCardInstance*> found; //pinned, but what they point at was not looked at yet
    std::set<const void*> seen; //abilities and choosers that were looked at

    void addOld(MTGCardInstance* card);
    void addZone(MTGGameZone* zone);
    void follow(MTGCardInstance* card);
};

#endif
