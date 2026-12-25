#include "PrecompiledHeader.h"

#include "CardRefs.h"
#include "ActionLayer.h"
#include "ActionStack.h"
#include "DuelLayers.h"
#include "ExtraCost.h"
#include "GameObserver.h"
#include "ManaCost.h"
#include "MTGAbility.h"
#include "MTGCardInstance.h"
#include "MTGGameZones.h"
#include "PlayRestrictions.h"
#include "Player.h"
#include "TargetChooser.h"

#include <algorithm>

void CardRefs::addOld(MTGCardInstance* card)
{
    for (; card; card = card->previous)
    {
        card->pinned = false;
        Old o;
        o.key = card;
        o.card = card;
        old.push_back(o);
    }
}

void CardRefs::add(const Targetable* card)
{
    if (!card)
        return;
    Old o;
    o.key = card;
    o.card = NULL;
    std::vector<Old>::iterator it = std::lower_bound(old.begin(), old.end(), o);
    if (it == old.end() || it->key != card || it->card->pinned)
        return;
    it->card->pinned = true;
    found.push_back(it->card);
}

void CardRefs::add(TargetChooser* chooser)
{
    if (chooser && seen.insert(chooser).second)
        chooser->reach(*this);
}

void CardRefs::add(ActionElement* ability)
{
    if (ability && seen.insert(ability).second)
        ability->reach(*this);
}

void CardRefs::add(ManaCost* cost)
{
    if (!cost)
        return;
    if (cost->extraCosts)
    {
        add(cost->extraCosts->source);
        for (size_t i = 0; i < cost->extraCosts->costs.size(); ++i)
        {
            ExtraCost* extra = cost->extraCosts->costs[i];
            add(extra->source);
            add(extra->target);
            add(extra->tc);
        }
    }
    add(cost->getKicker());
    add(cost->getAlternative());
    add(cost->getBuyback());
    add(cost->getFlashback());
    add(cost->getRetrace());
    add(cost->getBestow());
    add(cost->getMorph());
    add(cost->getSuspend());
}

void CardRefs::follow(MTGCardInstance* card)
{
    add(card->next);
    add(card->target);
    add(card->auraParent);
    add(card->ProvokeTarget);
    add(card->Provoker);
    add(card->defenser);
    add(card->banding);
    add(card->isAttacking);
    add(card->storedCard);
    add(card->storedSourceCard);
    add(card->myPair);
    add(card->shackled);
    add(card->seized);
    add(card->hauntedCard);
    add(card->revealedLast);
    add(card->tokCard);
    add(card->tokOrig);
    add(card->getManaCost());
    for (size_t i = 0; i < card->backupTargets.size(); ++i)
        add(card->backupTargets[i]);
    for (std::list<MTGCardInstance*>::iterator it = card->blockers.begin(); it != card->blockers.end(); ++it)
        add(*it);
    const std::vector<MTGCardInstance*>* lists[] = { &card->parentCards, &card->childrenCards, &card->imprintedCards, &card->cantBeBlockerOfCards };
    for (int l = 0; l < 4; ++l)
        for (size_t i = 0; i < lists[l]->size(); ++i)
            add((*lists[l])[i]);
}

void CardRefs::addZone(MTGGameZone* zone)
{
    if (!zone)
        return;
    for (size_t i = 0; i < zone->cards.size(); ++i)
        follow(zone->cards[i]);
    for (size_t i = 0; i < zone->cardsSeenThisTurn.size(); ++i)
        add(zone->cardsSeenThisTurn[i]);
    for (size_t i = 0; i < zone->cardsSeenLastTurn.size(); ++i)
        add(zone->cardsSeenLastTurn[i]);
}

void CardRefs::pin(GameObserver* game)
{
    CardRefs refs;
    for (size_t p = 0; p < game->players.size(); ++p)
    {
        MTGPlayerCards* cards = game->players[p]->game;
        MTGGameZone* cleaned[] = { cards->inPlay, cards->graveyard };
        for (int z = 0; z < 2; ++z)
            for (size_t i = 0; i < cleaned[z]->cards.size(); ++i)
                refs.addOld(cleaned[z]->cards[i]->previous);
        for (size_t i = 0; i < cards->garbage->cards.size(); ++i)
            refs.addOld(cards->garbage->cards[i]);
    }
    if (refs.old.empty())
        return;
    std::sort(refs.old.begin(), refs.old.end());

    for (size_t p = 0; p < game->players.size(); ++p)
    {
        MTGPlayerCards* cards = game->players[p]->game;
        //what the garbage points at does not count: nothing looks at it any more
        MTGGameZone* zones[] = { cards->library, cards->graveyard, cards->hand, cards->inPlay, cards->stack, cards->removedFromGame,
            cards->reveal, cards->sideboard, cards->commandzone, cards->temp };
        for (int z = 0; z < 10; ++z)
            refs.addZone(zones[z]);
        //asked about every card that is played, also when the card they come from has moved on (Lavinia, Azorius Renegade)
        if (cards->playRestrictions)
            cards->playRestrictions->reach(refs);
    }
    refs.follow(&game->ExtraRules[0]);
    refs.follow(&game->ExtraRules[1]);
    refs.add(game->getCurrentTargetChooser());

    ActionLayer* abilities = game->mLayers->actionLayer();
    for (size_t i = 0; i < abilities->mObjects.size(); ++i)
        refs.add(static_cast<ActionElement*>(abilities->mObjects[i]));
    ActionStack* stack = game->mLayers->stackLayer();
    for (size_t i = 0; i < stack->mObjects.size(); ++i)
    {
        Interruptible* action = static_cast<Interruptible*>(stack->mObjects[i]);
        refs.add(action->source);
        if (action->state != NOT_RESOLVED)
            continue;
        if (action->type == ACTION_SPELL)
            refs.add(static_cast<Spell*>(action)->tc);
        else if (action->type == ACTION_ABILITY)
        {
            StackAbility* waiting = static_cast<StackAbility*>(action);
            refs.add(waiting->ability);
            for (size_t t = 0; t < waiting->targets.size(); ++t)
                refs.add(waiting->targets[t]);
        }
    }

    while (!refs.found.empty())
    {
        MTGCardInstance* card = refs.found.back();
        refs.found.pop_back();
        refs.follow(card);
    }
}
