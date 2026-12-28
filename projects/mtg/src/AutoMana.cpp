#include "PrecompiledHeader.h"

#include "AutoMana.h"
#include "ActionLayer.h"
#include "AllAbilities.h"
#include "DuelLayers.h"
#include "GameObserver.h"
#include "GameOptions.h"
#include "ManaCost.h"
#include "ManaCostHybrid.h"
#include "MTGAbility.h"
#include "MTGCardInstance.h"
#include "MTGGameZones.h"
#include "Player.h"
#include "Subtypes.h"

using std::vector;

namespace
{
    const int kFirstColor = Constants::MTG_COLOR_GREEN;
    const int kLastColor = Constants::MTG_COLOR_WASTE;
    const int kAnyColor = (2 << Constants::MTG_COLOR_WASTE) - 2;
    const int kSafeLife = 5;
    const size_t kMaxNeeds = 40;
    const int kMaxHybrids = 6;

    int getAmount(ManaCost * mana, int color)
    {
        int amount = mana->getCost(color);
        if (color == Constants::MTG_COLOR_WASTE)
            amount += mana->getCost(Constants::MTG_COLOR_ARTIFACT); //mana without color is stored in both ways
        return amount;
    }

    int getColors(ManaCost * mana)
    {
        int colors = 0;
        for (int color = kFirstColor; color <= kLastColor; ++color)
            if (getAmount(mana, color) > 0)
                colors |= 1 << color;
        return colors;
    }

    int getTotal(ManaCost * mana)
    {
        int total = 0;
        for (int color = kFirstColor; color <= kLastColor; ++color)
            total += getAmount(mana, color);
        return total;
    }

    //Only tapping it is fine. Whatever has another price is up to the player.
    bool isFree(AManaProducer * ability)
    {
        ManaCost * cost = ability->getCost();
        if (!cost)
            return true;
        if (cost->getConvertedCost() || cost->hasX())
            return false;
        if (cost->extraCosts)
            for (size_t i = 0; i < cost->extraCosts->costs.size(); ++i)
                if (!dynamic_cast<TapCost*>(cost->extraCosts->costs[i]))
                    return false;
        return true;
    }

    Player * getReceiver(AManaProducer * ability)
    {
        Targetable * target = ability->getTarget();
        if (MTGCardInstance * card = dynamic_cast<MTGCardInstance*>(target))
            return card->controller();
        return dynamic_cast<Player*>(target);
    }

    bool isHarmful(AManaProducer * ability)
    {
        return ability->andAbility != NULL;
    }
}

bool AutoMana::isEnabled(Player * player)
{
    if (player->playMode == Player::MODE_TEST_SUITE)
        return player->testAutoMana;
    if (player->getObserver() && player->getObserver()->isOnline())
        return true; //the same for both players, whatever their settings
    return !player->isAI() && !options[Options::DISABLEAUTOMANA].number;
}

bool AutoMana::isBusyFighting(MTGCardInstance * card)
{
    GameObserver * game = card->getObserver();
    if (!card->isCreature() || game->isInterrupting)
        return false;
    if (game->getCurrentGamePhase() == MTG_PHASE_COMBATATTACKERS)
        return card->controller() == game->currentPlayer && (card->attacker || card->canAttack());
    if (game->getCurrentGamePhase() == MTG_PHASE_COMBATBLOCKERS)
        return card->controller() != game->currentPlayer && (card->defenser || card->canBlock());
    return false;
}

vector<AutoMana::Source> AutoMana::getSources(Player * player, MTGCardInstance * except, bool allowDamage)
{
    vector<Source> sources;
    GameObserver * game = player->getObserver();
    if (!game || !game->mLayers || game->currentlyActing() != player)
        return sources;

    ActionLayer * layer = game->mLayers->actionLayer();
    for (size_t i = 0; i < layer->manaObjects.size(); ++i)
    {
        AManaProducer * ability = dynamic_cast<AManaProducer*>((MTGAbility *) layer->manaObjects[i]);
        if (!ability || !ability->source || ability->source == except || ability->source->controller() != player)
            continue;
        if (!ability->tap || !ability->output || getTotal(ability->output) < 1 || ability->Producing.find("manapool") != string::npos)
            continue;
        if (isHarmful(ability) && !(allowDamage && player->life > kSafeLife && dynamic_cast<AADamager*>(ability->andAbility)))
            continue;
        if (!isFree(ability) || ability->usesBeforeSideEffects.size() || getReceiver(ability) != player)
            continue;
        if (!ability->isReactingToClick(ability->source) || !ability->ActivatedAbility::isReactingToClick(ability->source))
            continue;

        size_t index = 0;
        while (index < sources.size() && sources[index].card != ability->source)
            ++index;
        if (index == sources.size())
        {
            Source source;
            source.card = ability->source;
            source.isFixed = false;
            source.weight = 0;
            sources.push_back(source);
        }
        Source& source = sources[index];
        if (isHarmful(ability))
            source.abilities.push_back(ability); //the last choice
        else
            source.abilities.insert(source.abilities.begin(), ability);
    }

    for (size_t i = 0; i < sources.size(); ++i)
    {
        Source& source = sources[i];
        size_t best = 0;
        for (size_t j = 1; j < source.abilities.size(); ++j)
            if (getTotal(source.abilities[j]->output) > getTotal(source.abilities[best]->output))
                best = j;
        if (getTotal(source.abilities[best]->output) > 1)
        {
            source.isFixed = true;
            source.abilities = vector<AManaProducer*>(1, source.abilities[best]);
        }
    }
    return sources;
}

bool AutoMana::assign(size_t unit, const vector<int>& needs, const vector<Unit>& units, vector<int>& needUnits, vector<bool>& visited)
{
    for (size_t i = 0; i < needs.size(); ++i)
    {
        if (visited[i] || !(needs[i] & units[unit].colors))
            continue;
        visited[i] = true;
        if (needUnits[i] < 0 || assign(needUnits[i], needs, units, needUnits, visited))
        {
            needUnits[i] = (int) unit;
            return true;
        }
    }
    return false;
}

//Finds a mana for each need. The first units are preferred.
bool AutoMana::match(const vector<int>& needs, const vector<Unit>& units, const vector<bool>& isUsable, vector<int>& needUnits)
{
    needUnits.assign(needs.size(), -1);
    size_t count = 0;
    for (size_t i = 0; i < units.size() && count < needs.size(); ++i)
    {
        if (units[i].source >= 0 && !isUsable[units[i].source])
            continue;
        vector<bool> visited(needs.size(), false);
        if (assign(i, needs, units, needUnits, visited))
            ++count;
    }
    return count == needs.size();
}

vector<AManaProducer*> AutoMana::plan(Player * player, ManaCost * cost, MTGCardInstance * source, int anyType)
{
    vector<AManaProducer*> result = plan(player, cost, getSources(player, source, false), anyType);
    if (result.empty())
        result = plan(player, cost, getSources(player, source, true), anyType);
    return result;
}

vector<AManaProducer*> AutoMana::plan(Player * player, ManaCost * cost, const vector<Source>& allSources, int anyType)
{
    vector<AManaProducer*> result;
    if (allSources.empty())
        return result;
    vector<Source> sources = allSources;

    //What the player could need later
    int demand[kLastColor + 1] = { 0 };
    int supply[kLastColor + 1] = { 0 };
    MTGGameZone * hand = player->game->hand;
    for (int i = 0; i < hand->nb_cards; ++i)
    {
        ManaCost * other = hand->cards[i]->getManaCost();
        if (other == cost || hand->cards[i]->isLand())
            continue;
        for (int color = kFirstColor; color <= kLastColor; ++color)
            demand[color] = MAX(demand[color], other->getCost(color));
    }
    vector<int> sourceColors;
    for (size_t i = 0; i < sources.size(); ++i)
    {
        int colors = 0;
        for (size_t j = 0; j < sources[i].abilities.size(); ++j)
            colors |= getColors(sources[i].abilities[j]->output);
        sourceColors.push_back(colors);
        for (int color = kFirstColor; color <= kLastColor; ++color)
            if (colors & (1 << color))
                ++supply[color];
    }

    const int generic = anyType ? cost->getConvertedCost() : cost->getCost(Constants::MTG_COLOR_ARTIFACT);
    for (size_t i = 0; i < sources.size(); ++i)
    {
        Source& source = sources[i];
        source.weight = 0;
        for (int color = kFirstColor; color < kLastColor; ++color)
            if (sourceColors[i] & (1 << color))
                source.weight += 4 + (demand[color] ? (supply[color] <= demand[color] ? 20 : 3) : 0);
        if (source.isFixed)
            source.weight += generic >= getTotal(source.abilities[0]->output) ? -10 : 80;
        for (size_t j = 0; j < source.abilities.size(); ++j)
            if (isHarmful(source.abilities[j]))
            {
                source.weight += 40;
                break;
            }
        if (source.card->isCreature())
            source.weight += 100;
        else if (!source.card->isLand())
            source.weight += 2;
        //It can do something else
        ActionLayer * layer = player->getObserver()->mLayers->actionLayer();
        for (size_t j = 0; j < layer->mObjects.size(); ++j)
        {
            ActivatedAbility * other = dynamic_cast<ActivatedAbility*>((ActionElement *) layer->mObjects[j]);
            if (other && other->source == source.card && !dynamic_cast<AManaProducer*>(other))
            {
                source.weight += 12;
                break;
            }
        }
    }
    vector<size_t> order;
    for (size_t i = 0; i < sources.size(); ++i)
    {
        size_t position = 0;
        while (position < order.size() && sources[order[position]].weight <= sources[i].weight)
            ++position;
        order.insert(order.begin() + position, i);
    }

    vector<Unit> units;
    ManaCost * pool = player->getManaPool();
    for (int n = kFirstColor; n <= kLastColor; ++n)
    {
        const int color = n == kFirstColor ? kLastColor : n - 1; //as ManaCost::Diff: mana without color goes first
        for (int i = 0; i < getAmount(pool, color); ++i)
        {
            Unit unit = { 1 << color, -1 };
            units.push_back(unit);
        }
    }
    for (size_t i = 0; i < order.size(); ++i)
    {
        const Source& source = sources[order[i]];
        if (!source.isFixed)
        {
            Unit unit = { sourceColors[order[i]], (int) order[i] };
            units.push_back(unit);
            continue;
        }
        for (int color = kFirstColor; color <= kLastColor; ++color)
            for (int j = 0; j < getAmount(source.abilities[0]->output, color); ++j)
            {
                Unit unit = { 1 << color, (int) order[i] };
                units.push_back(unit);
            }
    }

    int hybrids = 0;
    while (!anyType && cost->getHybridCost(hybrids))
        ++hybrids;
    if (hybrids > kMaxHybrids)
        return result;

    //Each hybrid symbol can be paid with one color or with the other one, the most expensive way ({2/W}) is tried last
    for (int choice = 0; choice < (1 << hybrids); ++choice)
    {
        vector<int> needs;
        int extra = generic;
        if (!anyType)
            for (int color = kFirstColor; color <= kLastColor; ++color)
                needs.insert(needs.end(), MAX(0, cost->getCost(color)), 1 << color);
        bool isDuplicate = false;
        for (int i = 0; i < hybrids; ++i)
        {
            ManaCostHybrid * hybrid = cost->getHybridCost(i);
            const bool isSecond = (choice & (1 << i)) != 0;
            if (hybrid->value1 == 1 && hybrid->value2 == 1 && hybrid->color1 && hybrid->color2)
            {
                needs.push_back((1 << hybrid->color1) | (1 << hybrid->color2));
                isDuplicate = isDuplicate || isSecond;
                continue;
            }
            const bool isFirstCheaper = hybrid->value1 <= hybrid->value2;
            const bool useFirst = isFirstCheaper != isSecond;
            const int color = useFirst ? hybrid->color1 : hybrid->color2;
            const int value = useFirst ? hybrid->value1 : hybrid->value2;
            if (color)
                needs.insert(needs.end(), value, 1 << color);
            else
                extra += value;
        }
        if (isDuplicate)
            continue;
        needs.insert(needs.end(), MAX(0, extra), kAnyColor);
        if (needs.empty() || needs.size() > kMaxNeeds)
            continue;

        vector<bool> isUsable(sources.size(), true);
        vector<int> needUnits;
        if (!match(needs, units, isUsable, needUnits))
            continue;

        //Anything that isn't necessary stays untapped, beginning with what is worth more
        isUsable.assign(sources.size(), false);
        for (size_t i = 0; i < needs.size(); ++i)
            if (units[needUnits[i]].source >= 0)
                isUsable[units[needUnits[i]].source] = true;
        for (size_t i = order.size(); i-- > 0;)
        {
            if (!isUsable[order[i]])
                continue;
            isUsable[order[i]] = false;
            if (!match(needs, units, isUsable, needUnits))
                isUsable[order[i]] = true;
        }
        if (!match(needs, units, isUsable, needUnits))
            continue;

        for (size_t i = 0; i < order.size(); ++i)
        {
            const Source& source = sources[order[i]];
            if (!isUsable[order[i]])
                continue;
            AManaProducer * ability = NULL;
            for (size_t j = 0; j < needs.size() && !ability; ++j)
                if (units[needUnits[j]].source == (int) order[i])
                    for (size_t k = 0; k < source.abilities.size() && !ability; ++k)
                        if (source.isFixed || (getColors(source.abilities[k]->output) & needs[j]))
                            ability = source.abilities[k];
            if (ability)
                result.push_back(ability);
        }

        //The rules of the game have the last word
        ManaCost * total = NEW ManaCost(pool);
        for (size_t i = 0; i < result.size(); ++i)
            for (int color = kFirstColor; color <= kLastColor; ++color)
                total->add(color, getAmount(result[i]->output, color));
        const bool isEnough = total->canAfford(cost, anyType) != 0;
        SAFE_DELETE(total);
        if (isEnough)
            return result;
        result.clear();
    }
    return result;
}

bool AutoMana::canPay(Player * player, ManaCost * cost, MTGCardInstance * source, int anyType, bool allowX)
{
    if (player->getManaPool()->canAfford(cost, anyType))
        return true;
    if (!isEnabled(player) || cost->hasSpecificX() || (cost->hasX() && !allowX))
        return false;
    return !plan(player, cost, source, anyType).empty();
}

bool AutoMana::prepare(Player * player, ManaCost * cost, MTGCardInstance * source, int anyType)
{
    //One at a time, because other cards can add mana when a land is tapped
    while (!player->getManaPool()->canAfford(cost, anyType))
    {
        if (!isEnabled(player))
            return false;
        vector<AManaProducer*> next = plan(player, cost, source, anyType);
        if (next.empty())
            return false;
        MTGCardInstance * card = next[0]->source;
        next[0]->reactToClick(card);
        if (!card->isTapped())
            return false;
    }
    return true;
}

int AutoMana::getAvailable(Player * player, MTGCardInstance * source)
{
    int total = player->getManaPool()->getConvertedCost();
    if (!isEnabled(player))
        return total;
    vector<Source> sources = getSources(player, source, false);
    for (size_t i = 0; i < sources.size(); ++i)
        total += sources[i].isFixed ? getTotal(sources[i].abilities[0]->output) : 1;
    return total;
}
