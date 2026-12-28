#include "PrecompiledHeader.h"

#include "AICombat.h"
#include "MTGCardInstance.h"
#include "Player.h"
#include "GameObserver.h"
#include "MTGGameZones.h"


long AICombat::evaluations = 0;
long AICombat::mostInOne = 0;

namespace
{
    const int kMax = 12; //creatures looked at on each side: the most valuable ones
    const float kWin = 1000;
    long gStopAt = 0; //no more fights are worked out for this choice once AICombat::evaluations gets here

    bool enough()
    {
        return AICombat::evaluations >= gStopAt;
    }

    struct Unit
    {
        MTGCardInstance* card;
        int power;
        int toughness; //damage that kills it
        bool first; //deals damage in the first strike step
        bool normal; //deals damage in the normal step
        bool deathtouch, trample, lifelink, indestructible, vigilance, infect, flanking;
        int minBlockers; //menace: 2
        float value;
    };

    struct Result
    {
        unsigned deadAttackers; //bit i: attackers.u[i]
        unsigned deadBlockers;
        int damage; //to the defending player
        int poison;
        int gainAttacker;
        int gainDefender;
        bool win; //the defending player is dead
    };

    struct Side
    {
        Unit u[kMax];
        int n;
        int life;
        int poison;
    };

    //One player attacks, the other blocks
    struct Fight
    {
        Side attackers;
        Side blockers;
        bool can[kMax][kMax]; //can[b][a]: blockers.u[b] may block attackers.u[a]
        bool immune[kMax][kMax]; //immune[b][a]: the attacker cannot hurt this blocker
        float lifeWeight;
        int budget; //block choices tried one by one up to this many, a search by steps above it

        float lifeValue(int life) const
        {
            return lifeWeight * AICombat::lifeCurve(life);
        }

        //What happens around one attacker with these blockers in front of it
        struct Clash
        {
            unsigned blockers; //bit b: blockers.u[b] is in front of it. 0: not worked out yet
            int damage, poison, gainAttacker, gainDefender;
            bool attackerDead;
            int deadCount;
            signed char dead[kMax]; //the blockers that die, in the order their value is counted
        };

        //The clashes worked out last, one for each attacker. From one choice of blocks to the next only one or two of them change.
        struct Clashes
        {
            Clash of[kMax];
            Clashes()
            {
                for (int a = 0; a < kMax; ++a)
                    of[a].blockers = 0;
            }
        };

        void clash(int a, unsigned mask, Clash& c) const
        {
            c.blockers = mask;
            c.damage = c.poison = c.gainAttacker = c.gainDefender = 0;
            c.deadCount = 0;
            const Unit& A = attackers.u[a];
            int who[kMax];
            int k = 0;
            for (int b = 0; b < blockers.n; ++b)
                if (mask & (1u << b))
                    who[k++] = b;

            //the attacker's damage goes to the blockers that need the least of it first
            int left[kMax], power[kMax];
            bool dead[kMax];
            for (int i = 0; i < k; ++i)
            {
                const Unit& B = blockers.u[who[i]];
                left[i] = B.toughness;
                power[i] = B.power;
                dead[i] = false;
                if (A.flanking && !B.flanking)
                {
                    --left[i];
                    power[i] = MAX(0, power[i] - 1);
                    if (left[i] <= 0 && !B.indestructible)
                        dead[i] = true;
                }
            }
            for (int i = 1; i < k; ++i)
                for (int j = i; j > 0 && left[j] < left[j - 1]; --j)
                {
                    std::swap(left[j], left[j - 1]);
                    std::swap(power[j], power[j - 1]);
                    std::swap(dead[j], dead[j - 1]);
                    std::swap(who[j], who[j - 1]);
                }

            int taken = 0;
            bool touched = false; //by a creature with deathtouch
            bool attackerDead = false;
            for (int step = 0; step < 2; ++step)
            {
                int pending[kMax];
                for (int i = 0; i < k; ++i)
                    pending[i] = 0;
                if (!attackerDead && (step == 0 ? A.first : A.normal))
                {
                    int p = A.power;
                    for (int i = 0; i < k && p > 0; ++i)
                    {
                        if (dead[i] || immune[who[i]][a])
                            continue;
                        const int give = MIN(p, A.deathtouch ? 1 : left[i]);
                        pending[i] = give;
                        p -= give;
                    }
                    if (A.lifelink)
                        c.gainAttacker += A.power - (A.trample ? 0 : p);
                    if (p > 0 && A.trample)
                    {
                        if (A.infect)
                            c.poison += p;
                        else
                            c.damage += p;
                    }
                }
                for (int i = 0; i < k; ++i)
                {
                    if (dead[i])
                        continue;
                    const Unit& B = blockers.u[who[i]];
                    if (!(step == 0 ? B.first : B.normal) || power[i] <= 0)
                        continue;
                    taken += power[i];
                    if (B.deathtouch)
                        touched = true;
                    if (B.lifelink)
                        c.gainDefender += power[i];
                }
                for (int i = 0; i < k; ++i)
                {
                    if (!pending[i])
                        continue;
                    left[i] -= pending[i];
                    if ((A.deathtouch || left[i] <= 0) && !blockers.u[who[i]].indestructible)
                        dead[i] = true;
                }
                if ((taken >= A.toughness || touched) && !A.indestructible)
                    attackerDead = true;
            }

            c.attackerDead = attackerDead;
            for (int i = 0; i < k; ++i)
                if (dead[i])
                    c.dead[c.deadCount++] = (signed char) who[i];
        }

        //What the fight does. attacking: bit i set = attackers.u[i] attacks. blockOf[b]: the attacker blockers.u[b] blocks, or -1.
        //Returns how good it is for the attacking player. known: the clashes of the choice before, of this same fight
        float resolve(unsigned attacking, const signed char* blockOf, Result* out, Clashes* known = NULL) const
        {
            ++AICombat::evaluations;
            Result r;
            r.deadAttackers = r.deadBlockers = 0;
            r.damage = r.poison = r.gainAttacker = r.gainDefender = 0;
            r.win = false;
            float score = 0;

            unsigned inFront[kMax];
            int howMany[kMax];
            for (int a = 0; a < attackers.n; ++a)
                inFront[a] = howMany[a] = 0;
            for (int b = 0; b < blockers.n; ++b)
                if (blockOf[b] >= 0)
                {
                    inFront[blockOf[b]] |= 1u << b;
                    ++howMany[blockOf[b]];
                }

            Clash fresh;
            for (int a = 0; a < attackers.n; ++a)
            {
                if (!(attacking & (1u << a)))
                    continue;
                const Unit& A = attackers.u[a];
                if (!howMany[a] || howMany[a] < A.minBlockers) //not enough of them: it is not blocked
                {
                    const int dealt = A.power * ((A.first ? 1 : 0) + (A.normal ? 1 : 0));
                    if (A.infect)
                        r.poison += dealt;
                    else
                        r.damage += dealt;
                    if (A.lifelink)
                        r.gainAttacker += dealt;
                    continue;
                }

                Clash& c = known ? known->of[a] : fresh;
                if (!known || c.blockers != inFront[a])
                    clash(a, inFront[a], c);
                r.damage += c.damage;
                r.poison += c.poison;
                r.gainAttacker += c.gainAttacker;
                r.gainDefender += c.gainDefender;
                if (c.attackerDead)
                {
                    r.deadAttackers |= 1u << a;
                    score -= A.value;
                }
                for (int i = 0; i < c.deadCount; ++i)
                {
                    r.deadBlockers |= 1u << c.dead[i];
                    score += blockers.u[c.dead[i]].value;
                }
            }

            if (r.damage >= blockers.life || blockers.poison + r.poison >= 10)
            {
                r.win = true;
                score = kWin + score * 0.01f;
            }
            else
            {
                score += lifeValue(blockers.life) - lifeValue(blockers.life - r.damage + r.gainDefender);
                score += lifeValue(attackers.life + r.gainAttacker) - lifeValue(attackers.life);
                score += lifeValue(10 - blockers.poison) - lifeValue(10 - blockers.poison - r.poison);
            }
            if (out)
                *out = r;
            return score;
        }

        //The blocks that are worst for the attacking player. usable: bit b set = blockers.u[b] may be used.
        float bestBlocks(unsigned attacking, unsigned usable, signed char* blockOf) const
        {
            int options[kMax][kMax + 1]; //what each blocker can do: -1 and the attackers it may block
            int count[kMax];
            long combinations = 1;
            for (int b = 0; b < blockers.n; ++b)
            {
                count[b] = 0;
                options[b][count[b]++] = -1;
                if (usable & (1u << b))
                    for (int a = 0; a < attackers.n; ++a)
                        if ((attacking & (1u << a)) && can[b][a])
                            options[b][count[b]++] = a;
                if (combinations <= budget)
                    combinations *= count[b];
                blockOf[b] = -1;
            }

            Clashes known;
            float best = resolve(attacking, blockOf, NULL, &known);
            if (combinations <= 1)
                return best;

            signed char now[kMax];
            if (combinations <= budget)
            {
                //every choice
                int at[kMax];
                for (int b = 0; b < blockers.n; ++b)
                {
                    at[b] = 0;
                    now[b] = -1;
                }
                for (;;)
                {
                    int b = 0;
                    while (b < blockers.n && ++at[b] >= count[b])
                    {
                        at[b] = 0;
                        now[b] = -1;
                        ++b;
                    }
                    if (b >= blockers.n)
                        break;
                    now[b] = (signed char) options[b][at[b]];
                    if (enough())
                        break;
                    const float score = resolve(attacking, now, NULL, &known);
                    if (score < best)
                    {
                        best = score;
                        for (int i = 0; i < blockers.n; ++i)
                            blockOf[i] = now[i];
                    }
                }
                return best;
            }

            //too many choices: from three starting points, change what one blocker does as long as that helps
            for (int start = 0; start < 3; ++start)
            {
                for (int b = 0; b < blockers.n; ++b)
                    now[b] = -1;
                if (start == 1)
                {
                    //one blocker in front of each attacker, the cheapest that may
                    for (int a = 0; a < attackers.n; ++a)
                    {
                        if (!(attacking & (1u << a)))
                            continue;
                        int pick = -1;
                        for (int b = 0; b < blockers.n; ++b)
                            if (now[b] < 0 && (usable & (1u << b)) && can[b][a]
                                && (pick < 0 || blockers.u[b].value < blockers.u[pick].value))
                                pick = b;
                        if (pick >= 0)
                            now[pick] = (signed char) a;
                    }
                }
                else if (start == 2)
                {
                    //everybody on the most valuable attacker
                    int big = -1;
                    for (int a = 0; a < attackers.n; ++a)
                        if ((attacking & (1u << a)) && (big < 0 || attackers.u[a].value > attackers.u[big].value))
                            big = a;
                    for (int b = 0; b < blockers.n && big >= 0; ++b)
                        if ((usable & (1u << b)) && can[b][big])
                            now[b] = (signed char) big;
                }
                float score = resolve(attacking, now, NULL, &known);
                for (int round = 0; round < 4 * blockers.n && !enough(); ++round)
                {
                    int bestB = -1, bestOption = 0;
                    float bestScore = score;
                    for (int b = 0; b < blockers.n; ++b)
                    {
                        const signed char keep = now[b];
                        for (int o = 0; o < count[b]; ++o)
                        {
                            if (options[b][o] == keep)
                                continue;
                            now[b] = (signed char) options[b][o];
                            const float s = resolve(attacking, now, NULL, &known);
                            if (s < bestScore - 0.0001f)
                            {
                                bestScore = s;
                                bestB = b;
                                bestOption = options[b][o];
                            }
                        }
                        now[b] = keep;
                    }
                    if (bestB < 0)
                        break;
                    now[bestB] = (signed char) bestOption;
                    score = bestScore;
                }
                if (score < best)
                {
                    best = score;
                    for (int i = 0; i < blockers.n; ++i)
                        blockOf[i] = now[i];
                }
            }
            return best;
        }
    };

    Unit unitOf(MTGCardInstance* card, float value)
    {
        Unit u;
        u.card = card;
        u.power = MAX(0, card->has(Constants::COMBATTOUGHNESS) ? card->toughness : card->power);
        u.toughness = MAX(1, (card->life > 0 && card->life < card->toughness) ? card->life : card->toughness);
        const bool firstStrike = card->has(Constants::FIRSTSTRIKE) != 0;
        const bool doubleStrike = card->has(Constants::DOUBLESTRIKE) != 0;
        u.first = firstStrike || doubleStrike;
        u.normal = !firstStrike || doubleStrike;
        u.deathtouch = card->has(Constants::DEATHTOUCH) || card->has(Constants::PERPETUALDEATHTOUCH);
        u.trample = card->has(Constants::TRAMPLE) != 0;
        u.lifelink = card->has(Constants::LIFELINK) || card->has(Constants::PERPETUALLIFELINK);
        u.indestructible = card->has(Constants::INDESTRUCTIBLE) != 0;
        u.vigilance = card->has(Constants::VIGILANCE) != 0;
        u.infect = card->has(Constants::INFECT) != 0;
        u.flanking = card->has(Constants::FLANKING) != 0;
        u.minBlockers = card->has(Constants::THREEBLOCKERS) ? 3 : card->has(Constants::MENACE) ? 2 : 1;
        u.value = value;
        return u;
    }

    //The most valuable ones first, and not more than fit
    void fill(Side& side, const std::vector<MTGCardInstance*>& cards, const AICombat& combat, Player* owner)
    {
        std::vector<std::pair<float, MTGCardInstance*> > sorted;
        for (size_t i = 0; i < cards.size(); ++i)
            sorted.push_back(std::make_pair(-combat.value(cards[i]), cards[i]));
        std::stable_sort(sorted.begin(), sorted.end());
        side.n = 0;
        for (size_t i = 0; i < sorted.size() && side.n < kMax; ++i)
            side.u[side.n++] = unitOf(sorted[i].second, -sorted[i].first);
        side.life = owner->life;
        side.poison = owner->poisonCount;
    }

    void rules(Fight& fight)
    {
        for (int b = 0; b < fight.blockers.n; ++b)
            for (int a = 0; a < fight.attackers.n; ++a)
            {
                MTGCardInstance* blocker = fight.blockers.u[b].card;
                MTGCardInstance* attacker = fight.attackers.u[a].card;
                fight.can[b][a] = blocker->couldBlock(attacker) != 0;
                fight.immune[b][a] = blocker->protectedAgainst(attacker) != 0;
            }
    }

    int indexOf(const Side& side, MTGCardInstance* card)
    {
        for (int i = 0; i < side.n; ++i)
            if (side.u[i].card == card)
                return i;
        return -1;
    }

    std::vector<MTGCardInstance*> creatures(Player* player)
    {
        std::vector<MTGCardInstance*> result;
        MTGGameZone* zone = player->game->inPlay;
        for (int i = 0; i < zone->nb_cards; ++i)
            if (zone->cards[i]->isCreature())
                result.push_back(zone->cards[i]);
        return result;
    }
}


//ln(1 + life): what life is worth grows slower and slower. (From a table: the PSP's logf does not link.)
float AICombat::lifeCurve(int life)
{
    static const float kTable[41] = {
        0.0000f, 0.6931f, 1.0986f, 1.3863f, 1.6094f, 1.7918f, 1.9459f, 2.0794f,
        2.1972f, 2.3026f, 2.3979f, 2.4849f, 2.5649f, 2.6391f, 2.7081f, 2.7726f,
        2.8332f, 2.8904f, 2.9444f, 2.9957f, 3.0445f, 3.0910f, 3.1355f, 3.1781f,
        3.2189f, 3.2581f, 3.2958f, 3.3322f, 3.3673f, 3.4012f, 3.4340f, 3.4657f,
        3.4965f, 3.5264f, 3.5553f, 3.5835f, 3.6109f, 3.6376f, 3.6636f, 3.6889f,
        3.7136f
    };
    float more = 0;
    while (life > 40)
    {
        more += 0.6931f;
        life = (life - 1) / 2;
    }
    return kTable[MAX(life, 0)] + more;
}

float AICombat::value(MTGCardInstance* card) const
{
    float keywords = 0;
    static const int kGood[] = { Constants::FLYING, Constants::FIRSTSTRIKE, Constants::DOUBLESTRIKE, Constants::DOUBLESTRIKE,
        Constants::DEATHTOUCH, Constants::LIFELINK, Constants::TRAMPLE, Constants::VIGILANCE, Constants::INDESTRUCTIBLE,
        Constants::INDESTRUCTIBLE, Constants::UNBLOCKABLE, Constants::SHROUD, Constants::HEXPROOF, Constants::REACH,
        Constants::MENACE, Constants::INFECT };
    for (size_t i = 0; i < sizeof(kGood) / sizeof(kGood[0]); ++i)
        if (card->has(kGood[i]))
            keywords += 1;
    int cost = card->getManaCost() ? card->getManaCost()->getConvertedCost() : 0;
    cost = MIN(cost, 8);
    return mParams.v[AIParams::VALUE_BASE] + mParams.v[AIParams::VALUE_POWER] * (float) MAX(card->power, 0)
        + mParams.v[AIParams::VALUE_TOUGHNESS] * (float) MAX(card->toughness, 0) + mParams.v[AIParams::VALUE_KEYWORD] * keywords
        + mParams.v[AIParams::VALUE_COST] * (float) cost;
}

std::vector<MTGCardInstance*> AICombat::attack(Player* me, const std::vector<MTGCardInstance*>& candidates,
    const std::vector<MTGCardInstance*>& forced)
{
    std::vector<MTGCardInstance*> result;
    if (candidates.empty())
        return result;
    Player* them = me->opponent();
    const long before = evaluations;
    gStopAt = evaluations + (long) mParams.v[AIParams::MOST];

    //now: I attack, they block with what is untapped
    Fight now;
    now.lifeWeight = mParams.v[AIParams::LIFE];
    now.budget = (int) mParams.v[AIParams::BUDGET];
    fill(now.attackers, candidates, *this, me);
    std::vector<MTGCardInstance*> theirs = creatures(them);
    std::vector<MTGCardInstance*> theirBlockers;
    for (size_t i = 0; i < theirs.size(); ++i)
        if (theirs[i]->canBlock())
            theirBlockers.push_back(theirs[i]);
    fill(now.blockers, theirBlockers, *this, them);
    rules(now);

    //their next turn: they attack with what is left, I block with what did not attack
    Fight later;
    later.lifeWeight = now.lifeWeight;
    later.budget = now.budget;
    std::vector<MTGCardInstance*> theirAttackers;
    for (size_t i = 0; i < theirs.size(); ++i)
        if (!theirs[i]->has(Constants::CANTATTACK) && !(theirs[i]->has(Constants::DEFENSER) && !theirs[i]->has(Constants::CANATTACK)))
            theirAttackers.push_back(theirs[i]);
    fill(later.attackers, theirAttackers, *this, them);
    std::vector<MTGCardInstance*> mine = creatures(me);
    std::vector<MTGCardInstance*> myBlockers;
    for (size_t i = 0; i < mine.size(); ++i)
        if (!mine[i]->has(Constants::CANTBLOCK) && (!mine[i]->isTapped() || mine[i]->has(Constants::CANBLOCKTAPPED)))
            myBlockers.push_back(mine[i]);
    fill(later.blockers, myBlockers, *this, me);
    rules(later);

    unsigned must = 0;
    for (size_t i = 0; i < forced.size(); ++i)
    {
        const int at = indexOf(now.attackers, forced[i]);
        if (at >= 0)
            must |= 1u << at;
    }

    const float risk = mParams.v[AIParams::RISK];
    const int n = now.attackers.n;
    const unsigned all = n >= 32 ? 0xffffffffu : ((1u << n) - 1);

    //how good is it to attack with these?
    struct Judge
    {
        const Fight& now;
        Fight& later;
        float risk;
        float operator()(unsigned attacking) const
        {
            signed char blockOf[kMax];
            Result r;
            now.bestBlocks(attacking, 0xffffffffu, blockOf);
            float score = now.resolve(attacking, blockOf, &r);
            --AICombat::evaluations;
            if (r.win)
                return score;

            //what they can do to me afterwards
            unsigned theirAttack = 0;
            for (int i = 0; i < later.attackers.n; ++i)
            {
                const int was = indexOf(now.blockers, later.attackers.u[i].card);
                if (was < 0 || !(r.deadBlockers & (1u << was)))
                    theirAttack |= 1u << i;
            }
            unsigned home = 0;
            for (int i = 0; i < later.blockers.n; ++i)
            {
                const int was = indexOf(now.attackers, later.blockers.u[i].card);
                if (was < 0 || !(attacking & (1u << was)))
                    home |= 1u << i;
                else if (now.attackers.u[was].vigilance && !(r.deadAttackers & (1u << was)))
                    home |= 1u << i;
            }
            if (!theirAttack)
                return score;
            later.attackers.life = now.blockers.life - r.damage + r.gainDefender;
            later.attackers.poison = now.blockers.poison + r.poison;
            later.blockers.life = now.attackers.life + r.gainAttacker;
            float worst = later.bestBlocks(theirAttack, home, blockOf);
            //they need not attack with everything: the ones that nothing at home can block
            unsigned free = 0;
            for (int a = 0; a < later.attackers.n; ++a)
            {
                if (!(theirAttack & (1u << a)))
                    continue;
                bool blockable = false;
                for (int b = 0; b < later.blockers.n && !blockable; ++b)
                    blockable = (home & (1u << b)) && later.can[b][a];
                if (!blockable)
                    free |= 1u << a;
            }
            if (free && free != theirAttack)
                worst = MAX(worst, later.bestBlocks(free, home, blockOf));
            if (worst > 0)
                score -= risk * worst;
            return score;
        }
    };
    Judge judge = { now, later, risk };

    unsigned best = must;
    float bestScore = judge(must);
    if (n <= (int) mParams.v[AIParams::ATTACKERS_ALL])
    {
        //every choice
        //(the choices with most attackers first: if the time runs out, the careful ones are the ones not looked at)
        for (unsigned attacking = all; attacking <= all && !enough(); --attacking)
        {
            if ((attacking & must) != must || attacking == must)
                continue;
            const float score = judge(attacking);
            if (score > bestScore + 0.0001f)
            {
                bestScore = score;
                best = attacking;
            }
        }
    }
    else
    {
        //too many: from nobody, from everybody and from each one that is good alone, add or take away one as long as that helps
        unsigned alone = must;
        for (int i = 0; i < n; ++i)
            if (judge(must | (1u << i)) > bestScore + 0.0001f)
                alone |= 1u << i;
        const unsigned starts[3] = { must, all, alone };
        for (int s = 0; s < 3; ++s)
        {
            unsigned attacking = starts[s];
            float score = judge(attacking);
            for (int round = 0; round < 2 * n && !enough(); ++round)
            {
                int flip = -1;
                float flipScore = score;
                for (int i = 0; i < n; ++i)
                {
                    if (must & (1u << i))
                        continue;
                    const float t = judge(attacking ^ (1u << i));
                    if (t > flipScore + 0.0001f)
                    {
                        flipScore = t;
                        flip = i;
                    }
                }
                if (flip < 0)
                    break;
                attacking ^= 1u << flip;
                score = flipScore;
            }
            if (score > bestScore + 0.0001f)
            {
                bestScore = score;
                best = attacking;
            }
        }
    }

    for (int i = 0; i < n; ++i)
        if (best & (1u << i))
            result.push_back(now.attackers.u[i].card);
    mostInOne = MAX(mostInOne, evaluations - before);
    return result;
}

std::vector<std::pair<MTGCardInstance*, MTGCardInstance*> > AICombat::block(Player* me, const std::vector<MTGCardInstance*>& blockers)
{
    std::vector<std::pair<MTGCardInstance*, MTGCardInstance*> > result;
    Player* them = me->opponent();
    std::vector<MTGCardInstance*> theirs = creatures(them);
    std::vector<MTGCardInstance*> attackers;
    for (size_t i = 0; i < theirs.size(); ++i)
        if (theirs[i]->isAttacker())
            attackers.push_back(theirs[i]);
    if (attackers.empty() || blockers.empty())
        return result;

    Fight fight;
    fight.lifeWeight = mParams.v[AIParams::LIFE];
    fight.budget = (int) mParams.v[AIParams::BUDGET] * 8; //nothing else is searched around this one: it may look further
    fill(fight.attackers, attackers, *this, them);
    fill(fight.blockers, blockers, *this, me);
    rules(fight);

    signed char blockOf[kMax];
    const unsigned all = (1u << fight.attackers.n) - 1;
    const long before = evaluations;
    gStopAt = evaluations + (long) mParams.v[AIParams::MOST];
    fight.bestBlocks(all, 0xffffffffu, blockOf);
    mostInOne = MAX(mostInOne, evaluations - before);
    for (int b = 0; b < fight.blockers.n; ++b)
        if (blockOf[b] >= 0)
            result.push_back(std::make_pair(fight.blockers.u[b].card, fight.attackers.u[(int) blockOf[b]].card));
    return result;
}

std::vector<MTGCardInstance*> AICombat::order(MTGCardInstance* attacker, const std::vector<MTGCardInstance*>& blockers)
{
    std::vector<std::pair<float, MTGCardInstance*> > sorted;
    const bool deathtouch = attacker->has(Constants::DEATHTOUCH) || attacker->has(Constants::PERPETUALDEATHTOUCH);
    for (size_t i = 0; i < blockers.size(); ++i)
    {
        //least damage needed first; among equals the most valuable
        const float need = deathtouch ? 1.0f : (float) MAX(1, blockers[i]->toughness);
        sorted.push_back(std::make_pair(need - 0.001f * value(blockers[i]), blockers[i]));
    }
    std::stable_sort(sorted.begin(), sorted.end());
    std::vector<MTGCardInstance*> result;
    for (size_t i = 0; i < sorted.size(); ++i)
        result.push_back(sorted[i].second);
    return result;
}
