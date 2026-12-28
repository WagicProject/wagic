#include "PrecompiledHeader.h"

#include "AIPlayerUrza.h"
#include "ActionLayer.h"
#include "ActionStack.h"
#include "DuelLayers.h"
#include "ExtraCost.h"
#include "MTGRules.h"
#include "PlayRestrictions.h"

namespace
{
    const char * const kAcademy = "Tolarian Academy";
    const char * const kMatter = "Mind Over Matter";
    const char * const kSpiral = "Time Spiral";
    const char * const kRecall = "Ancestral Recall";
    const char * const kStroke = "Stroke of Genius";
    const char * const kGeyser = "Braingeyser";
    const char * const kTwister = "Timetwister";
    const char * const kWindfall = "Windfall";
    const int kMostMulligans = 3;
    const int kLeastX = 4; //fewer cards than this are not worth a Stroke of Genius

    bool isDrawX(const string& name)
    {
        return name == kStroke || name == kGeyser;
    }

    AManaProducer * producerIn(MTGAbility * ability)
    {
        if (GenericActivatedAbility * generic = dynamic_cast<GenericActivatedAbility *> (ability))
            ability = generic->ability;
        if (AForeach * each = dynamic_cast<AForeach *> (ability))
            ability = each->ability;
        return dynamic_cast<AManaProducer *> (ability);
    }

    int timesOf(MTGAbility * ability)
    {
        if (GenericActivatedAbility * generic = dynamic_cast<GenericActivatedAbility *> (ability))
            ability = generic->ability;
        AForeach * each = dynamic_cast<AForeach *> (ability);
        return each ? each->checkActivation() : 1;
    }
}

AIPlayerUrza::AIPlayerUrza(GameObserver *observer, string file, string fileSmall, string avatarFile, MTGDeck * deck) :
    AIPlayerBaka(observer, file, fileSmall, avatarFile, deck), mPool(0), mPoolBlue(0), mMana(0), mBlue(0), mArtifacts(0), mWhoDraws(NULL)
{
}

void AIPlayerUrza::findSources()
{
    mSources.clear();
    mPool = getManaPool()->getConvertedCost();
    mPoolBlue = getManaPool()->getCost(Constants::MTG_COLOR_BLUE);
    mArtifacts = 0;
    for (int i = 0; i < game->inPlay->nb_cards; ++i)
        if (game->inPlay->cards[i]->hasType(Subtypes::TYPE_ARTIFACT)) ++mArtifacts;

    ActionLayer * layer = observer->mLayers->actionLayer();
    for (size_t i = 1; i < layer->mObjects.size(); ++i)
    {
        MTGAbility * ability = dynamic_cast<MTGAbility *> (layer->mObjects[i]);
        AManaProducer * producer = ability ? producerIn(ability) : NULL;
        MTGCardInstance * card = producer ? ability->source : NULL;
        if (!card || card->controller() != this || !game->inPlay->hasCard(card) || !ability->isReactingToClick(card, NULL)) continue;
        Source source;
        source.card = card;
        source.ability = ability;
        const int times = timesOf(ability);
        source.amount = producer->output->getConvertedCost() * times;
        source.blue = producer->output->getCost(Constants::MTG_COLOR_BLUE) * times;
        if (source.amount <= 0) continue;
        const string name = card->getName();
        source.order = name == kAcademy ? 2 : name == "Black Lotus" || name == "Lotus Petal" ? 3 : source.blue ? 1 : 0;
        bool known = false;
        for (size_t k = 0; k < mSources.size() && !known; ++k)
            if (mSources[k].card == card)
            {
                known = true; //a Lotus has a line for every colour
                if (source.blue > mSources[k].blue) mSources[k] = source;
            }
        if (!known) mSources.push_back(source);
    }
    mMana = mPool;
    mBlue = mPoolBlue;
    for (size_t i = 0; i < mSources.size(); ++i)
    {
        mMana += mSources[i].amount;
        mBlue += mSources[i].blue;
    }
}

MTGCardInstance * AIPlayerUrza::inHand(const char * name) const
{
    for (int i = 0; i < game->hand->nb_cards; ++i)
        if (game->hand->cards[i]->getName() == name) return game->hand->cards[i];
    return NULL;
}

MTGCardInstance * AIPlayerUrza::onTable(const char * name) const
{
    for (int i = 0; i < game->inPlay->nb_cards; ++i)
        if (game->inPlay->cards[i]->getName() == name) return game->inPlay->cards[i];
    return NULL;
}

MTGCardInstance * AIPlayerUrza::drawSpell(int& price) const
{
    price = 2;
    MTGCardInstance * card = inHand(kGeyser);
    if (card) return card;
    price = 3;
    return inHand(kStroke);
}

bool AIPlayerUrza::canCast(MTGCardInstance * card)
{
    if (!card || PlayRestriction::CAN_PLAY != game->playRestrictions->canPutIntoZone(card, game->stack)) return false;
    //never more cards than there are: that loses the duel
    const int left = game->library->nb_cards;
    if (card->getName() == kRecall) return left >= 3;
    if (card->getName() == kWindfall) return left >= std::max(game->hand->nb_cards - 1, opponent()->game->hand->nb_cards);
    return true;
}

bool AIPlayerUrza::canMake(int mana, int blue) const
{
    return mMana >= mana && mBlue >= blue;
}

bool AIPlayerUrza::cast(MTGCardInstance * card, int mana, int blue, int x)
{
    if (!canCast(card) || !canMake(mana, blue)) return false;
    if (mPool >= mana && mPoolBlue >= blue)
    {
        if (x >= 0) card->setX = x;
        clickstream.push(NEW AIAction(this, card));
        return true;
    }
    //the mana stays in the pool until the end of the main phase: nothing is lost by taking too much
    int best = -1;
    for (size_t i = 0; i < mSources.size(); ++i)
    {
        if (mPool >= mana && !mSources[i].blue) continue;
        if (best < 0 || mSources[i].order < mSources[best].order) best = (int) i;
    }
    if (best < 0) return false;
    clickstream.push(NEW AIAction(this, mSources[best].ability, mSources[best].card));
    return true;
}

bool AIPlayerUrza::playLand()
{
    MTGCardInstance * academy = onTable(kAcademy) ? NULL : inHand(kAcademy), * other = NULL;
    bool artifact = mArtifacts > 0; //without one, the Academy gives nothing
    for (int i = 0; i < game->hand->nb_cards; ++i)
    {
        MTGCardInstance * card = game->hand->cards[i];
        if (card->isLand() && card->getName() != kAcademy) other = card;
        if (card->hasType(Subtypes::TYPE_ARTIFACT) && !card->getManaCost()->getConvertedCost()) artifact = true;
    }
    MTGCardInstance * land = academy && (artifact || !other) ? academy : other;
    if (!land || PlayRestriction::CAN_PLAY != game->playRestrictions->canPutIntoZone(land, game->inPlay)) return false;
    clickstream.push(NEW AIAction(this, land));
    return true;
}

bool AIPlayerUrza::playArtifact(int most)
{
    for (int cost = 0; cost <= most; ++cost)
        for (int i = 0; i < game->hand->nb_cards; ++i)
        {
            MTGCardInstance * card = game->hand->cards[i];
            if (card->hasType(Subtypes::TYPE_ARTIFACT) && card->getManaCost()->getConvertedCost() == cost && cast(card, cost, 0)) return true;
        }
    return false;
}

MTGCardInstance * AIPlayerUrza::leastNeeded(MTGCardInstance * keep) const
{
    MTGCardInstance * result = NULL;
    int lowest = 100;
    for (int i = 0; i < game->hand->nb_cards; ++i)
    {
        MTGCardInstance * card = game->hand->cards[i];
        if (card == keep) continue;
        const string name = card->getName();
        const int need = isDrawX(name) ? 9 : name == kSpiral ? 8 : name == kTwister || name == kWindfall ? 7 : name == kRecall ? 6 : 1;
        if (need < lowest)
        {
            lowest = need;
            result = card;
        }
    }
    return result;
}

//Discards the card the turn needs least to untap the Academy
bool AIPlayerUrza::untapAcademy()
{
    MTGCardInstance * academy = onTable(kAcademy), * matter = onTable(kMatter);
    if (!academy || !matter || !academy->isTapped()) return false;
    int price;
    MTGCardInstance * keep = drawSpell(price);
    if (!keep) keep = inHand(kSpiral);
    if (!keep) keep = inHand(kTwister);
    if (!keep) keep = inHand(kWindfall);
    MTGCardInstance * discard = leastNeeded(keep);
    if (!discard) return false;
    ActionLayer * layer = observer->mLayers->actionLayer();
    for (size_t i = 1; i < layer->mObjects.size(); ++i)
    {
        MTGAbility * ability = dynamic_cast<MTGAbility *> (layer->mObjects[i]);
        if (!ability || ability->source != matter || !dynamic_cast<AAUntapper *> (AbilityFactory::getCoreAbility(ability))) continue;
        ExtraCosts * costs = ability->getCost() ? ability->getCost()->extraCosts : NULL;
        if (!costs || costs->costs.empty() || !ability->isReactingToClick(matter, NULL)) continue;
        costs->costs[0]->setSource(matter);
        costs->tryToSetPayment(discard);
        if (!costs->isPaymentSet()) return false;
        clickstream.push(NEW AIAction(this, ability, matter, academy));
        return true;
    }
    return false;
}

//The spell with X: at the opponent if that ends the duel, else for himself
bool AIPlayerUrza::drawOrWin(MTGCardInstance * spell)
{
    if (!spell) return false;
    const bool geyser = spell->getName() == kGeyser;
    const int price = geyser ? 2 : 3, blue = geyser ? 2 : 1;
    const int deadly = opponent()->game->library->nb_cards + 1;
    if (canMake(deadly + price, blue))
    {
        mWhoDraws = opponent();
        return cast(spell, deadly + price, blue, deadly);
    }
    const int x = std::min(mMana - price, (int) game->library->nb_cards);
    if (x < kLeastX) return false;
    mWhoDraws = this;
    return cast(spell, x + price, blue, x);
}

bool AIPlayerUrza::overMatter()
{
    if (!onTable(kMatter) || !onTable(kAcademy)) return false;
    //the Academy first: every untapping counts from there
    for (size_t i = 0; i < mSources.size(); ++i)
        if (mSources[i].order == 2)
        {
            clickstream.push(NEW AIAction(this, mSources[i].ability, mSources[i].card));
            return true;
        }
    if (canCast(inHand(kRecall)) && canMake(1, 1))
    {
        mWhoDraws = this;
        return cast(inHand(kRecall), 1, 1);
    }
    int price;
    MTGCardInstance * spell = drawSpell(price);
    if (spell)
    {
        const int deadly = opponent()->game->library->nb_cards + 1 + price;
        const int reach = mMana + mArtifacts * (game->hand->nb_cards - 1);
        const bool enough = mMana >= deadly || (reach < deadly && mMana >= game->library->nb_cards + price);
        if (!enough && untapAcademy()) return true;
        return drawOrWin(spell);
    }
    MTGCardInstance * seven = inHand(kSpiral);
    if (!seven) seven = inHand(kTwister);
    if (!seven) seven = inHand(kWindfall);
    if (!canCast(seven)) return false;
    //the rest of the hand is lost with any of them, so it makes mana first
    if (untapAcademy()) return true;
    return seven->getName() == kSpiral ? cast(seven, 6, 2) : cast(seven, 3, 1);
}

bool AIPlayerUrza::worthKeeping() const
{
    int mana = 0, blue = 0, artifacts = 0, land = 0, landBlue = 0;
    for (int i = 0; i < game->hand->nb_cards; ++i)
    {
        MTGCardInstance * card = game->hand->cards[i];
        const string name = card->getName();
        if (card->hasType(Subtypes::TYPE_ARTIFACT)) ++artifacts;
        else if (card->isLand() && name != kAcademy)
        {
            land = std::max(land, name == "Ancient Tomb" ? 2 : 1);
            if (name == "Island") landBlue = 1;
        }
        if (name == "Black Lotus") mana += 3, blue += 3;
        else if (name == "Lotus Petal" || name == "Mox Sapphire") ++mana, ++blue;
        else if (name == "Mana Crypt" || name == "Mana Vault") mana += 2; //the Vault: less what it costs
        else if (name == "Sol Ring" || name == "Mox Emerald") ++mana;
    }
    bool begin = land > 0; //an artifact that costs mana needs some first
    for (int i = 0; i < game->hand->nb_cards && !begin; ++i)
        begin = game->hand->cards[i]->hasType(Subtypes::TYPE_ARTIFACT) && !game->hand->cards[i]->getManaCost()->getConvertedCost();
    if (!begin) return false;
    const bool academy = inHand(kAcademy) != NULL && (!land || artifacts > 1);
    mana += academy ? artifacts : land;
    blue += academy ? artifacts : landBlue;
    if (!blue) return false;
    if (inHand(kRecall) || (mana >= 3 && (inHand(kTwister) || inHand(kWindfall)))) return true;
    if (mana >= 6 && blue >= 2 && inHand(kSpiral)) return true;
    if (mana >= 3 + kLeastX && (inHand(kStroke) || inHand(kGeyser))) return true;
    return mana >= 6 && blue >= 4 && academy && inHand(kMatter);
}

//After a mulligan: a second land first, then the most expensive of what is there twice, then the most expensive
MTGCardInstance * AIPlayerUrza::chooseForBottom()
{
    MTGCardInstance * result = NULL;
    int worst = -1;
    MTGCardInstance * academy = inHand(kAcademy);
    int lands = 0;
    for (int i = 0; i < game->hand->nb_cards; ++i)
    {
        MTGCardInstance * card = game->hand->cards[i];
        int cost = card->getManaCost()->getConvertedCost();
        if (card->isLand())
            cost = academy ? (card == academy ? -1 : 50) : lands++ ? 50 : 0;
        if (cost > worst)
        {
            worst = cost;
            result = card;
        }
    }
    return result ? result : AIPlayerBaka::chooseForBottom();
}

void AIPlayerUrza::act()
{
    if (observer->turn < 2 && !game->inPlay->nb_cards && !game->graveyard->nb_cards)
        while (mulliganCount < kMostMulligans && !worthKeeping())
            observer->Mulligan(this);
    findSources();
    if (playLand() || playArtifact(0)) return;
    int price;
    MTGCardInstance * spell = drawSpell(price);
    if (spell && canMake(opponent()->game->library->nb_cards + 1 + price, price == 2 ? 2 : 1) && drawOrWin(spell)) return;
    if (playArtifact(1)) return;
    if (onTable(kMatter) && onTable(kAcademy))
    {
        overMatter();
        return;
    }
    if (canCast(inHand(kRecall)) && canMake(1, 1))
    {
        mWhoDraws = this;
        if (cast(inHand(kRecall), 1, 1)) return;
    }
    if (onTable(kAcademy) && !onTable(kMatter) && game->hand->nb_cards >= 3 && cast(inHand(kMatter), 6, 4)) return;
    //Time Spiral untaps the lands: whatever they give is taken first
    if (canCast(inHand(kSpiral)) && canMake(6, 2))
    {
        for (size_t i = 0; i < mSources.size(); ++i)
            if (mSources[i].card->isLand())
            {
                clickstream.push(NEW AIAction(this, mSources[i].ability, mSources[i].card));
                return;
            }
        if (cast(inHand(kSpiral), 6, 2)) return;
    }
    if (mMana >= 14 + price && drawOrWin(spell)) return;
    if (cast(inHand(kTwister), 3, 1) || cast(inHand(kWindfall), 3, 1)) return;
    if (drawOrWin(spell)) return;
    if (!onTable(kMatter)) cast(inHand(kMatter), 6, 4); //for the next turn
}

bool AIPlayerUrza::answer()
{
    ActionLayer * layer = observer->mLayers->actionLayer();
    if (layer->menuObject)
    {
        MTGCardInstance * card = dynamic_cast<MTGCardInstance *> (layer->menuObject);
        if (!card || card->getName() != kSpiral) return false;
        if (layer->abilitiesMenu->isMultipleChoice)
            layer->ButtonPressedOnMultipleChoice(0);
        else
            layer->doReactTo(0);
        return true;
    }
    TargetChooser * tc = observer->getCurrentTargetChooser();
    if (!tc || tc->Owner != this || !tc->source) return false;
    const string name = tc->source->getName();
    if (isDrawX(name) || name == kRecall)
    {
        clickstream.push(NEW AIAction(this, mWhoDraws ? mWhoDraws : this));
        return true;
    }
    if (name == kSpiral)
    {
        vector<Targetable *> lands;
        for (int i = 0; i < game->inPlay->nb_cards && lands.size() < 6; ++i)
            if (game->inPlay->cards[i]->isLand() && game->inPlay->cards[i]->isTapped()) lands.push_back(game->inPlay->cards[i]);
        if (lands.empty()) return false;
        clickstream.push(NEW AIAction(this, NULL, tc->source, lands));
        return true;
    }
    return false;
}

int AIPlayerUrza::computeActions()
{
    if (observer->currentlyActing() != this) return 0;
    if (answer()) return 1;
    if (observer->mLayers->actionLayer()->menuObject || observer->getCurrentTargetChooser()) return AIPlayerBaka::computeActions();
    const int phase = observer->getCurrentGamePhase();
    if (observer->currentPlayer != this || observer->isInterrupting == this) return 1; //he only cares about his own turn
    if (observer->mLayers->stackLayer()->count(0, NOT_RESOLVED)) return 1;
    if (phase == MTG_PHASE_FIRSTMAIN || phase == MTG_PHASE_SECONDMAIN) act();
    return 1;
}

//Could this player do anything about a spell now? In doubt, yes
bool AIPlayerUrza::hasAnswer(Player * player)
{
    bool mana = player->getManaPool()->getConvertedCost() > 0;
    MTGGameZone * field = player->game->battlefield;
    for (int i = 0; i < field->nb_cards; ++i)
    {
        MTGCardInstance * card = field->cards[i];
        if (card->isTapped())
            continue;
        if (!card->isLand() || card->magicText.find("target(") != string::npos || card->magicText.find("becomes(") != string::npos)
            return true;
        mana = true;
    }
    for (int i = 0; i < player->game->hand->nb_cards; ++i)
    {
        MTGCardInstance * card = player->game->hand->cards[i];
        if (!card->hasType(Subtypes::TYPE_INSTANT) && !card->has(Constants::FLASH) && !card->has(Constants::ASFLASH))
            continue;
        if (mana || !card->getManaCost()->getConvertedCost() || card->getManaCost()->getAlternative())
            return true;
    }
    for (int i = 0; mana && i < player->game->graveyard->nb_cards; ++i)
        if (player->game->graveyard->cards[i]->getManaCost()->getFlashback())
            return true;
    return false;
}
