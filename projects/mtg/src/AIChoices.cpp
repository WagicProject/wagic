#include "PrecompiledHeader.h"

//What the computer player weighs before it does something: how to pay, what to answer, what to keep for later.
//(The fights are in AICombat.cpp, the old rules of thumb in AIPlayerBaka.cpp.)

#include "AIPlayerBaka.h"
#include "AICombat.h"
#include "AIHints.h"
#include "ActionLayer.h"
#include "ActionStack.h"
#include "DuelLayers.h"
#include "PhaseRing.h"
#include "Subtypes.h"
#include "ManaCostHybrid.h"

#include <algorithm>

namespace
{
    //a land, or anything else that gives mana, and the ways to use it (a dual land has two)
    struct Source
    {
        MTGCardInstance * card;
        std::vector<AManaProducer*> ways;
        int colours; //bits: the colours it can give
        int order; //the ones to use first have less
        bool used;
        int most; //mana it gives at best
    };

    bool usedBefore(const Source& a, const Source& b)
    {
        return a.order < b.order;
    }

    struct Payment
    {
        std::vector<Source> sources;
        std::vector<int> pips; //coloured mana still to pay, each the colours that will do (bits)
        int generic; //mana of any colour still to pay; below 0: some is left over
        std::vector<MTGAbility*> taps;
        int budget;

        bool fill()
        {
            if (--budget < 0)
                return false;
            if (pips.empty())
            {
                const size_t before = taps.size();
                std::vector<size_t> added;
                int left = generic;
                for (size_t i = 0; i < sources.size() && left > 0; ++i)
                    if (!sources[i].used)
                    {
                        added.push_back(i);
                        sources[i].used = true;
                        taps.push_back(sources[i].ways[0]);
                        left -= sources[i].ways[0]->output->getConvertedCost();
                    }
                if (left <= 0)
                    return true;
                for (size_t i = 0; i < added.size(); ++i)
                    sources[added[i]].used = false;
                taps.resize(before);
                return false;
            }
            //first the mana that the fewest sources can give
            size_t rarest = 0;
            int fewest = 1000;
            for (size_t p = 0; p < pips.size(); ++p)
            {
                int count = 0;
                for (size_t i = 0; i < sources.size(); ++i)
                    if (!sources[i].used && (sources[i].colours & pips[p]))
                        ++count;
                if (!count)
                    return false;
                if (count < fewest)
                {
                    fewest = count;
                    rarest = p;
                }
            }
            for (size_t i = 0; i < sources.size(); ++i)
            {
                if (sources[i].used || !(sources[i].colours & pips[rarest]))
                    continue;
                for (size_t w = 0; w < sources[i].ways.size(); ++w)
                {
                    AManaProducer * way = sources[i].ways[w];
                    bool gives = false;
                    for (int c = 1; c < Constants::MTG_COLOR_LAND; ++c)
                        if ((pips[rarest] & (1 << c)) && way->output->getCost(c) > 0)
                            gives = true;
                    if (!gives)
                        continue;
                    const std::vector<int> pipsBefore = pips;
                    const int genericBefore = generic;
                    use(way->output, rarest);
                    sources[i].used = true;
                    taps.push_back(way);
                    if (fill())
                        return true;
                    taps.pop_back();
                    sources[i].used = false;
                    pips = pipsBefore;
                    generic = genericBefore;
                }
            }
            return false;
        }

        //mana that is there (from a source, or in the pool): coloured costs first (this one before all others), the rest pays for anything
        void use(ManaCost * mana, size_t firstPip)
        {
            int left = mana->getConvertedCost();
            for (int c = 1; c < Constants::MTG_COLOR_LAND; ++c)
                for (int n = mana->getCost(c); n > 0; --n)
                {
                    size_t which = pips.size();
                    if (firstPip < pips.size() && (pips[firstPip] & (1 << c)))
                        which = firstPip;
                    else
                        for (size_t p = 0; p < pips.size() && which == pips.size(); ++p)
                            if (pips[p] & (1 << c))
                                which = p;
                    if (which == pips.size())
                        break;
                    pips.erase(pips.begin() + which);
                    firstPip = pips.size();
                    --left;
                }
            generic -= left;
        }
    };
}

vector<MTGAbility*> AIPlayerBaka::findPayment(MTGCardInstance * target, ManaCost * cost, int anytypeofmana)
{
    Payment pay;
    pay.generic = 0;
    pay.budget = 300;
    const int total = cost->getConvertedCost();
    if (cost->getCost(Constants::MTG_COLOR_LAND))
        return pay.taps;
    if (anytypeofmana)
        pay.generic = total;
    else
    {
        pay.generic = cost->getCost(Constants::MTG_COLOR_ARTIFACT);
        for (int c = 1; c < Constants::MTG_COLOR_LAND; ++c)
            for (int n = cost->getCost(c); n > 0; --n)
                pay.pips.push_back(1 << c);
        for (unsigned int i = 0; cost->getHybridCost(i); ++i)
        {
            ManaCostHybrid * hybrid = cost->getHybridCost(i);
            if (hybrid->value1 == 1 && hybrid->value2 == 1 && hybrid->color1 && hybrid->color2)
                pay.pips.push_back((1 << hybrid->color1) | (1 << hybrid->color2));
            else if (hybrid->value1 == 1 && hybrid->color1)
                pay.pips.push_back(1 << hybrid->color1); //{2/w}: as if it were {w}
            else if (hybrid->value2 == 1 && hybrid->color2)
                pay.pips.push_back(1 << hybrid->color2);
            else
                return pay.taps;
        }
    }
    int most = getManaPool()->getConvertedCost();
    if (most)
        pay.use(getManaPool(), pay.pips.size());

    ActionLayer * layer = observer->mLayers->actionLayer();
    for (size_t i = 0; i < layer->manaObjects.size(); ++i)
    {
        AManaProducer * way = dynamic_cast<AManaProducer*> ((MTGAbility*) layer->manaObjects[i]);
        if (!way || !way->source || way->source == target || way->output->getConvertedCost() < 1)
            continue;
        if (way->getCost() && way->getCost()->extraCosts && !way->getCost()->extraCosts->canPay())
            continue;
        if (!canHandleCost(way) || !way->isReactingToClick(way->source))
            continue;
        size_t at = 0;
        while (at < pay.sources.size() && pay.sources[at].card != way->source)
            ++at;
        if (at == pay.sources.size())
        {
            Source source;
            source.card = way->source;
            source.colours = 0;
            source.order = 0;
            source.used = false;
            source.most = 0;
            pay.sources.push_back(source);
        }
        Source& source = pay.sources[at];
        source.ways.push_back(way);
        source.most = std::max(source.most, way->output->getConvertedCost());
        for (int c = 1; c < Constants::MTG_COLOR_LAND; ++c)
            if (way->output->getCost(c) > 0)
                source.colours |= 1 << c;
    }
    //lands of one colour first, then the ones with a choice; a creature could still attack or block
    for (size_t i = 0; i < pay.sources.size(); ++i)
    {
        Source& source = pay.sources[i];
        most += source.most;
        for (int c = 1; c < Constants::MTG_COLOR_LAND; ++c)
            if (source.colours & (1 << c))
                source.order += 2;
        if (source.card->isCreature())
            source.order += 20;
    }
    if (most < total)
        return pay.taps;
    std::stable_sort(pay.sources.begin(), pay.sources.end(), usedBefore);
    if (!pay.fill())
        pay.taps.clear();
    else if (cost->hasX()) //all the rest goes into the x
        for (size_t i = 0; i < pay.sources.size(); ++i)
            if (!pay.sources[i].used)
                pay.taps.push_back(pay.sources[i].ways[0]);
    return pay.taps;
}

//
// What a card is for, read from its text
//
namespace
{
    std::string textOf(MTGCardInstance * card)
    {
        std::string text = card->magicText;
        std::transform(text.begin(), text.end(), text.begin(), ::tolower);
        return text;
    }

    bool has(const std::string& text, const char * what)
    {
        return text.find(what) != std::string::npos;
    }

    bool atInstantSpeed(MTGCardInstance * card)
    {
        return card->hasType(Subtypes::TYPE_INSTANT) || card->has(Constants::FLASH) || card->has(Constants::ASFLASH);
    }

    int costOf(MTGCardInstance * card)
    {
        return card->getManaCost() ? card->getManaCost()->getConvertedCost() : 0;
    }

    //"all(creature[-flying]) ..." of a wipe: where the effect on a creature stands and what it is
    struct Sweep
    {
        std::string targets;
        int damage; //0: destroys, whatever the toughness
        bool buries; //not stopped by indestructible
        float share; //how much of its value a creature loses: back to the hand is not dead
    };

    std::vector<Sweep> sweepsOf(const std::string& text, int x)
    {
        std::vector<Sweep> result;
        for (size_t at = text.find("all("); at != std::string::npos; at = text.find("all(", at + 4))
        {
            const size_t end = text.find(')', at);
            if (end == std::string::npos)
                break;
            Sweep sweep;
            sweep.targets = text.substr(at + 4, end - at - 4);
            sweep.damage = 0;
            sweep.buries = false;
            sweep.share = 1;
            if (sweep.targets.compare(0, 8, "creature") && sweep.targets.compare(0, 1, "*"))
                continue;
            const size_t bar = sweep.targets.find('|');
            if (bar != std::string::npos && sweep.targets.find("battlefield", bar) == std::string::npos)
                continue;
            size_t line = text.rfind('\n', at);
            line = line == std::string::npos ? 0 : line + 1;
            const std::string before = text.substr(line, at - line);
            if (has(before, "kicker") || has(before, "overload") || has(before, "lord(") || has(before, "@"))
                continue;
            const size_t damage = before.rfind("damage:");
            if (before.size() >= 8 && !before.compare(before.size() - 8, 8, "destroy "))
                ;
            else if (before.size() >= 5 && !before.compare(before.size() - 5, 5, "bury "))
                sweep.buries = true;
            else if (before.size() >= 14 && !before.compare(before.size() - 14, 14, "moveto(exile) "))
                sweep.buries = true;
            else if (before.size() >= 13 && !before.compare(before.size() - 13, 13, "moveto(hand) "))
            {
                sweep.buries = true;
                sweep.share = 0.4f;
            }
            else if (damage != std::string::npos && before.find(' ', damage) == before.size() - 1)
                sweep.damage = before[damage + 7] == 'x' ? x : atoi(before.c_str() + damage + 7);
            else if (!text.compare(end + 1, 2, " -") && text.find("/-", end) != std::string::npos && text.find("/-", end) < end + 6)
            {
                sweep.damage = atoi(text.c_str() + text.find("/-", end) + 2);
                sweep.buries = true;
            }
            else
                continue;
            if (!sweep.damage && damage != std::string::npos && !sweep.buries)
                continue; //x is 0
            result.push_back(sweep);
        }
        return result;
    }
}

int AIPlayerBaka::roleOf(MTGCardInstance * card)
{
    if (card->isCreature() || card->isLand() || !(card->hasType(Subtypes::TYPE_INSTANT) || card->hasType(Subtypes::TYPE_SORCERY)))
        return ROLE_NONE;
    const std::string text = textOf(card);
    if (has(text, "fizzle") && has(card->spellTargetType, "stack"))
        return ROLE_COUNTER;
    if (has(text, "preventallcombatdamage"))
        return ROLE_FOG;
    if (!sweepsOf(text, 1).empty())
        return ROLE_WIPE;
    if (!card->spellTargetType.size() && (has(text, "draw:") || has(text, "reveal:") || (has(text, "|mylibrary") && has(text, "moveto(hand)"))))
        return ROLE_DRAW;
    if (has(text, "ueot") || has(text, "prevent"))
        return ROLE_TRICK;
    if (card->spellTargetType.size() && (has(text, "damage:") || has(text, "destroy") || has(text, "bury") || has(text, "moveto(") || has(text, "/-")))
        return ROLE_REMOVAL;
    return ROLE_NONE;
}

//positive: the player who is asked gains. (Also right for the opponent's wipe: then it says what I would gain by it.)
float AIPlayerBaka::wipeGain(MTGCardInstance * card, int x)
{
    const std::vector<Sweep> sweeps = sweepsOf(textOf(card), x);
    AICombat combat(params);
    TargetChooserFactory factory(observer);
    float gain = 0;
    for (int side = 0; side < 2; ++side)
    {
        Player * owner = observer->players[side];
        for (int i = 0; i < owner->game->inPlay->nb_cards; ++i)
        {
            MTGCardInstance * creature = owner->game->inPlay->cards[i];
            if (!creature->isCreature())
                continue;
            float lost = 0;
            for (size_t s = 0; s < sweeps.size(); ++s)
            {
                if (sweeps[s].damage && creature->life > sweeps[s].damage)
                    continue;
                if (!sweeps[s].buries && creature->has(Constants::INDESTRUCTIBLE))
                    continue;
                TargetChooser * tc = factory.createTargetChooser(sweeps[s].targets, card);
                if (tc && tc->canTarget(creature, true))
                    lost = MAX(lost, sweeps[s].share);
                SAFE_DELETE(tc);
            }
            gain += (owner == this ? -1 : 1) * lost * combat.value(creature);
        }
    }
    return gain;
}

int AIPlayerBaka::incomingDamage()
{
    int damage = 0;
    MTGGameZone * zone = opponent()->game->inPlay;
    for (int i = 0; i < zone->nb_cards; ++i)
    {
        MTGCardInstance * card = zone->cards[i];
        if (!card->isAttacker())
            continue;
        int power = MAX(card->power, 0) * (card->has(Constants::DOUBLESTRIKE) ? 2 : 1);
        if (!card->blockers.empty())
        {
            if (!card->has(Constants::TRAMPLE))
                continue;
            for (std::list<MTGCardInstance*>::iterator it = card->blockers.begin(); it != card->blockers.end(); ++it)
                power -= MAX((*it)->toughness, 0);
        }
        damage += MAX(power, 0);
    }
    return damage;
}

//
// Playing a card chosen beforehand
//
MTGCardInstance * AIPlayerBaka::tryCard(ManaCost * mana, MTGCardInstance * card)
{
    if (comboCards.size())
        return NULL; //in the middle of a combo: that goes first
    const int role = roleOf(card);
    mIgnoreHints = role == ROLE_COUNTER || (role == ROLE_FOG && params.on(AIParams::FOG)) || (role == ROLE_WIPE && params.v[AIParams::WIPE] > 0) || pieceComesFirst(card);
    AIHint * hintBefore = comboHint;
    mOnly = card;
    mSearching = true;
    MTGCardInstance * found = FindCardToPlay(mana, "*");
    mSearching = mIgnoreHints = false;
    mOnly = NULL;
    if (found != card)
    {
        comboHint = hintBefore; //the search may have begun a combo with another card
        comboCards.clear();
    }
    return found == card ? card : NULL;
}

bool AIPlayerBaka::notNow(MTGCardInstance * card)
{
    if (mSearching)
        return card != mOnly;
    if (card->isLand())
        return false;
    const int role = params.on(AIParams::FOG) || params.on(AIParams::WIPE) || params.on(AIParams::HOLD) ? roleOf(card) : ROLE_NONE;
    if (role == ROLE_FOG && params.on(AIParams::FOG))
        return true;
    if (role == ROLE_WIPE && params.v[AIParams::WIPE] > 0)
        return true;
    if (params.on(AIParams::HOLD) && atInstantSpeed(card) && !card->isCreature())
        return role == ROLE_DRAW;
    return false;
}

bool AIPlayerBaka::castCard(MTGCardInstance * card)
{
    ManaCost * cost = card->getManaCost();
    if (game->graveyard->hasCard(card) && !card->has(Constants::CANPLAYFROMGRAVEYARD) && !card->has(Constants::TEMPFLASHBACK))
        cost = cost->getFlashback() ? cost->getFlashback() : cost->getRetrace();
    else if (payAlternative == OTHER)
        cost = cost->getAlternative();
    else if (payAlternative == MORPH)
        cost = cost->getMorph();
    if (!cost || !payTheManaCost(cost, card->has(Constants::ANYTYPEOFMANA), card, gotPayments))
        return false;
    clickstream.push(NEW AIAction(this, card));
    gotPayments.clear();
    return true;
}

bool AIPlayerBaka::answer()
{
    ActionStack * stack = observer->mLayers->stackLayer();
    Interruptible * top = stack->getLatest(NOT_RESOLVED);
    Spell * spell = dynamic_cast<Spell*> (top);
    if (!top || (spell && spell->source->controller() == this))
        return false;
    const bool stepEnds = dynamic_cast<NextGamePhase*> (top) != NULL;
    if (!spell && !stepEnds)
        return false;
    const int phase = observer->getCurrentGamePhase();
    const bool theirTurn = observer->currentPlayer != this;
    if (stepEnds && !(theirTurn && (phase == MTG_PHASE_COMBATBLOCKERS || phase == MTG_PHASE_ENDOFTURN)))
        return false;

    //the cards that would do something now, the best first
    std::vector<std::pair<float, MTGCardInstance*> > wanted;
    MTGGameZone * zones[] = { game->hand, game->graveyard };
    for (int z = 0; z < 2; ++z)
        for (int i = 0; i < zones[z]->nb_cards; ++i)
        {
            MTGCardInstance * card = zones[z]->cards[i];
            if (!atInstantSpeed(card) || !card->getManaCost())
                continue;
            if (z && !card->getManaCost()->getFlashback() && !card->has(Constants::CANPLAYFROMGRAVEYARD) && !card->has(Constants::TEMPFLASHBACK))
                continue;
            const int role = roleOf(card);
            float good = 0;
            if (spell)
            {
                if (role != ROLE_COUNTER)
                    continue;
                TargetChooserFactory factory(observer);
                TargetChooser * tc = factory.createTargetChooser(card);
                const bool can = tc && tc->canTarget(spell->source);
                SAFE_DELETE(tc);
                if (!can || spell->source->has(Constants::NOFIZZLE))
                    continue;
                good = 20.0f - (float) costOf(card); //the cheapest one that does it
            }
            else if (phase == MTG_PHASE_COMBATBLOCKERS)
            {
                if (role == ROLE_FOG && mFogTurn != observer->turn)
                {
                    const int damage = incomingDamage();
                    if (damage >= life)
                        good = 100;
                    else if (damage >= 4 && damage * 3 >= life)
                        good = 10;
                }
                else if (role == ROLE_WIPE && params.v[AIParams::WIPE] > 0)
                {
                    good = wipeGain(card, 0);
                    if (incomingDamage() >= life && good > 0)
                        good += 50;
                    else if (good < params.v[AIParams::WIPE])
                        good = 0;
                }
            }
            else if (role == ROLE_DRAW || role == ROLE_REMOVAL || (role == ROLE_NONE && card->isCreature()))
                good = 1.0f + (float) costOf(card);
            if (good > 0)
                wanted.push_back(std::make_pair(-good, card));
        }
    if (wanted.empty())
        return false;
    std::stable_sort(wanted.begin(), wanted.end());
    ManaCost * mana = getPotentialMana();
    mana->add(getManaPool());
    bool done = false;
    for (size_t i = 0; i < wanted.size() && !done; ++i)
    {
        MTGCardInstance * card = wanted[i].second;
        if (!roleOf(card) || roleOf(card) == ROLE_DRAW)
            if (effectBadOrGood(card) == BAKA_EFFECT_BAD && !card->getManaCost()->hasX())
                continue;
        done = tryCard(mana, card) && castCard(card);
        if (done && roleOf(card) == ROLE_FOG)
            mFogTurn = observer->turn;
    }
    delete mana;
    nextCardToPlay = NULL;
    return done;
}

//
// My own main phase
//
MTGCardInstance * AIPlayerBaka::planMain(ManaCost * mana)
{
    if (params.on(AIParams::PLAN) && hints)
        for (int i = 0; i < game->hand->nb_cards; ++i)
            if (pieceComesFirst(game->hand->cards[i]) && tryCard(mana, game->hand->cards[i]))
                return game->hand->cards[i];
    MTGCardInstance * best = NULL;
    float most = 0;
    int have = -1;
    for (int i = 0; i < game->hand->nb_cards; ++i)
    {
        MTGCardInstance * card = game->hand->cards[i];
        if (card->isLand() || !card->getManaCost())
            continue;
        const bool x = card->getManaCost()->hasX() != 0;
        if (x && have < 0)
        {
            std::map<MTGCardInstance*, bool> sources;
            const std::vector<JGuiObject*>& all = observer->mLayers->actionLayer()->manaObjects;
            have = getManaPool()->getConvertedCost();
            for (size_t m = 0; m < all.size(); ++m)
            {
                AManaProducer * way = dynamic_cast<AManaProducer*> ((MTGAbility*) all[m]);
                if (way && way->source && !sources[way->source] && way->isReactingToClick(way->source) && canHandleCost(way))
                {
                    sources[way->source] = true;
                    ++have;
                }
            }
        }
        const int xIs = x ? have - costOf(card) : 0;
        if (params.v[AIParams::WIPE] > 0 && roleOf(card) == ROLE_WIPE && !has(textOf(card), "[attacking"))
        {
            const float gain = wipeGain(card, xIs);
            if (gain >= params.v[AIParams::WIPE] && gain > most)
            {
                if (tryCard(mana, card))
                {
                    most = gain;
                    best = card;
                }
            }
        }
    }
    return best ? tryCard(mana, best) : NULL; //again: gotPayments must be about this one
}

namespace
{
    //the colours a land gives, as bits
    int coloursOf(MTGCardInstance * land)
    {
        static const char * const kAdd[] = { "add{g}", "add{u}", "add{r}", "add{b}", "add{w}" };
        static const char * const kBasic[] = { "forest", "island", "mountain", "swamp", "plains" };
        const std::string text = textOf(land);
        int colours = 0;
        for (int c = 0; c < 5; ++c)
            if (has(text, kAdd[c]) || land->hasSubtype(kBasic[c]))
                colours |= 2 << c;
        if (has(text, "chosencolor"))
            colours = 62;
        return colours;
    }

    void needs(ManaCost * cost, int * need)
    {
        for (int c = 1; c <= 5; ++c)
            need[c] = MAX(need[c], cost->getCost(c));
    }
}

//What this land adds to the ones I have: colours for my hand, untapped if the mana is of use now
float AIPlayerBaka::landWorth(MTGCardInstance * land, bool useNow)
{
    int have[6] = { 0, 0, 0, 0, 0, 0 }, need[6] = { 0, 0, 0, 0, 0, 0 };
    for (int i = 0; i < game->inPlay->nb_cards; ++i)
        if (game->inPlay->cards[i]->isLand())
        {
            const int colours = coloursOf(game->inPlay->cards[i]);
            for (int c = 1; c <= 5; ++c)
                if (colours & (1 << c))
                    ++have[c];
        }
    for (int i = 0; i < game->hand->nb_cards; ++i)
        if (!game->hand->cards[i]->isLand() && game->hand->cards[i]->getManaCost())
            needs(game->hand->cards[i]->getManaCost(), need);
    const int colours = coloursOf(land);
    const std::string text = textOf(land);
    float good = 0;
    for (int c = 1; c <= 5; ++c)
        if (colours & (1 << c))
            good += need[c] > have[c] ? (have[c] ? 2.0f : 4.0f) : need[c] ? 0.3f : 0.0f;
    if (has(text, "tap(noevent)") && !has(text, "untap"))
        good += useNow ? -3.0f : 1.0f;
    if (!colours && !game->inPlay->findByName(land->name)) //the parts of Urza's machine
        good += 0.5f;
    if (pieceComesFirst(land))
        good += 3.0f;
    return good;
}

//The land that lets me play the most of my hand
MTGCardInstance * AIPlayerBaka::chooseLand(ManaCost * mana)
{
    bool useNow = false; //something in my hand costs exactly the mana I would have with one land more
    for (int i = 0; i < game->hand->nb_cards; ++i)
        if (!game->hand->cards[i]->isLand() && costOf(game->hand->cards[i]) == mana->getConvertedCost() + 1)
            useNow = true;
    std::vector<std::pair<float, MTGCardInstance*> > order;
    for (int i = 0; i < game->hand->nb_cards; ++i)
        if (game->hand->cards[i]->isLand())
            order.push_back(std::make_pair(-landWorth(game->hand->cards[i], useNow), game->hand->cards[i]));
    std::stable_sort(order.begin(), order.end());
    for (size_t i = 0; i < order.size(); ++i)
        if (tryCard(mana, order[i].second))
            return order[i].second;
    return FindCardToPlay(mana, "land"); //from the graveyard...
}

//
// Plans: the cards a deck wins with together, named in its file: plan(a|b;c)
//
const vector<vector<string> > * AIPlayerBaka::planOf(MTGCardInstance * card, size_t& piece)
{
    if (!hints || !card || !params.on(AIParams::PLAN))
        return NULL;
    std::string name = card->name;
    std::transform(name.begin(), name.end(), name.begin(), ::tolower);
    return hints->planWith(name, piece);
}

namespace
{
    bool holds(MTGGameZone * zone, const std::vector<std::string>& names, MTGCardInstance * but)
    {
        for (int i = 0; i < zone->nb_cards; ++i)
        {
            if (zone->cards[i] == but)
                continue;
            std::string name = zone->cards[i]->name;
            std::transform(name.begin(), name.end(), name.begin(), ::tolower);
            if (std::find(names.begin(), names.end(), name) != names.end())
                return true;
        }
        return false;
    }
}

//A permanent: until one is on the table. A spell: as soon as all the rest is there.
bool AIPlayerBaka::pieceComesFirst(MTGCardInstance * card)
{
    size_t piece = 0;
    const vector<vector<string> > * plan = planOf(card, piece);
    if (!plan)
        return false;
    if (!card->hasType(Subtypes::TYPE_INSTANT) && !card->hasType(Subtypes::TYPE_SORCERY))
        return !holds(game->inPlay, (*plan)[piece], card);
    for (size_t p = 0; p < plan->size(); ++p)
        if (p != piece && !holds(game->inPlay, (*plan)[p], card))
            return false;
    return true;
}

//
// Combos: the cards named in the hints of a deck
//
MTGCardInstance * AIPlayerBaka::startCombo(ManaCost * mana)
{
    if (!comboHint)
        return NULL;
    TargetChooserFactory factory(observer);
    comboCards.clear();
    for (size_t k = 0; k < comboHint->casting.size(); ++k)
    {
        TargetChooser * tc = factory.createTargetChooser(comboHint->casting[k], nextCardToPlay);
        for (int j = 0; tc && j < game->hand->nb_cards; ++j)
            if (tc->canTarget(game->hand->cards[j]) && std::find(comboCards.begin(), comboCards.end(), game->hand->cards[j]) == comboCards.end())
            {
                comboCards.push_back(game->hand->cards[j]);
                break;
            }
        SAFE_DELETE(tc);
    }
    if (comboCards.size())
    {
        MTGCardInstance * first = comboCards.back();
        ManaCost * cost = first->getManaCost();
        gotPayments.clear();
        payAlternative = NONE;
        if (!mana->canAfford(cost, 0) || cost->getKicker())
            gotPayments = canPayMana(first, cost, first->has(Constants::ANYTYPEOFMANA));
        if ((gotPayments.size() || mana->canAfford(cost, first->has(Constants::ANYTYPEOFMANA)))
            && game->playRestrictions->canPutIntoZone(first, game->stack) != PlayRestriction::CANT_PLAY)
        {
            comboCards.pop_back();
            if (!comboHint->cardTargets.size() && !comboCards.size())
                comboHint = NULL;
            return first;
        }
    }
    comboCards.clear();
    comboHint = NULL;
    return NULL;
}
