#ifndef _AUTO_MANA_H_
#define _AUTO_MANA_H_

#include <vector>

class AManaProducer;
class ManaCost;
class MTGCardInstance;
class Player;

/*
** Pays for the spells and abilities of the player: taps the lands (and what else gives mana) that are still needed.
** What can wait is kept for later: the creatures, the lands with several colors, the colors of the other cards in the hand.
** The mana that the player already has is always used first, so they can still choose by tapping something before.
*/
class AutoMana
{
public:
    static bool isEnabled(Player * player);

    //Can the player pay this, with the mana they have and the one they can get?
    //source is never tapped for its own ability. anyType: mana of any color can be used.
    static bool canPay(Player * player, ManaCost * cost, MTGCardInstance * source, int anyType, bool allowX = false);

    //Gets the missing mana. The cost still has to be paid afterwards.
    static bool prepare(Player * player, ManaCost * cost, MTGCardInstance * source, int anyType);

    //All the mana that the player has or can get
    static int getAvailable(Player * player, MTGCardInstance * source);

    //A click on this creature is meant to attack or block, not to use its abilities
    static bool isBusyFighting(MTGCardInstance * card);

private:
    struct Source
    {
        MTGCardInstance * card;
        std::vector<AManaProducer*> abilities;
        bool isFixed; //gives several mana at once, with its only ability
        int weight; //the lowest ones are used first
    };

    struct Unit //one mana
    {
        int colors; //one bit for each color that it can have
        int source; //-1 if the player already has it
    };

    static std::vector<Source> getSources(Player * player, MTGCardInstance * except, bool allowDamage);
    static std::vector<AManaProducer*> plan(Player * player, ManaCost * cost, MTGCardInstance * source, int anyType);
    static std::vector<AManaProducer*> plan(Player * player, ManaCost * cost, const std::vector<Source>& sources, int anyType);
    static bool match(const std::vector<int>& needs, const std::vector<Unit>& units, const std::vector<bool>& isUsable, std::vector<int>& needUnits);
    static bool assign(size_t unit, const std::vector<int>& needs, const std::vector<Unit>& units, std::vector<int>& needUnits, std::vector<bool>& visited);
};

#endif
