#include "PrecompiledHeader.h"

#include "DuelFacts.h"
#include "GameObserver.h"
#include "Damage.h"
#include "WEvent.h"
#include "Subtypes.h"

void DuelFacts::reset()
{
    for (int i = 0; i < 2; ++i)
    {
        lowestLife[i] = 100000;
        biggestHit[i] = spells[i] = kills[i] = 0;
    }
    counted = false;
}

void DuelFacts::see(GameObserver * game, WEvent * event)
{
    if (game->players.size() != 2)
        return;
    if (WEventZoneChange * move = dynamic_cast<WEventZoneChange *> (event))
    {
        if (!move->card || !move->from || !move->to)
            return;
        for (int i = 0; i < 2; ++i)
        {
            MTGPlayerCards * zones = game->players[i]->game;
            if (move->to == zones->stack && move->from != zones->stack && !move->card->isToken
                && (move->card->hasType(Subtypes::TYPE_INSTANT) || move->card->hasType(Subtypes::TYPE_SORCERY)))
                ++spells[i];
            if (move->from == zones->battlefield && move->card->hasType(Subtypes::TYPE_CREATURE)
                && (move->to == game->players[0]->game->graveyard || move->to == game->players[1]->game->graveyard))
                ++kills[1 - i];
        }
    }
    else if (WEventDamage * hit = dynamic_cast<WEventDamage *> (event))
    {
        for (int i = 0; i < 2; ++i)
            if (hit->damage && hit->damage->target == game->players[i])
                biggestHit[1 - i] = std::max(biggestHit[1 - i], hit->damage->damage);
    }
}

void DuelFacts::seeLife(GameObserver * game)
{
    if (game->players.size() == 2)
        for (int i = 0; i < 2; ++i)
            lowestLife[i] = std::min(lowestLife[i], game->players[i]->life);
}
