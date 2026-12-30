#ifndef _AI_COMBAT_H_
#define _AI_COMBAT_H_

#include <utility>
#include <vector>

#include "AIParams.h"

class MTGCardInstance;
class Player;

//The fight worked out before it happens: who should attack, and who should block whom.
//It knows power, toughness, first strike, double strike, deathtouch, trample, lifelink, indestructible, menace,
//flanking, infect, protection, and everything the game's own rules say about who may block whom.
//It does not know about tricks (a spell in the middle of the fight), regeneration or abilities that go off in it.
class AICombat
{
public:
    AICombat(const AIParams& params) : mParams(params) {}

    //My turn. candidates: my creatures that may attack. forced: the ones among them that have to.
    //Returns the ones that should: the choice that leaves me best off if the opponent then blocks as well as possible,
    //counting what they could do to me in their next turn while my attackers are tapped.
    std::vector<MTGCardInstance*> attack(Player* me, const std::vector<MTGCardInstance*>& candidates,
        const std::vector<MTGCardInstance*>& forced);

    //The opponent attacks. blockers: my creatures that may block. Returns (my creature, the attacker it blocks).
    std::vector<std::pair<MTGCardInstance*, MTGCardInstance*> > block(Player* me, const std::vector<MTGCardInstance*>& blockers);

    //One of my attackers is blocked by several: the order in which they get its damage (cheapest to kill first)
    std::vector<MTGCardInstance*> order(MTGCardInstance* attacker, const std::vector<MTGCardInstance*>& blockers);

    static float lifeCurve(int life);

    //What a creature on the table is worth to its owner
    float value(MTGCardInstance* card) const;

    static long evaluations; //how many fights were worked out, to know what this costs
    static long mostInOne; //...and the most for a single choice of attackers or blockers

private:
    const AIParams& mParams;
};

#endif
