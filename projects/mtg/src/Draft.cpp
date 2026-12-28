#include "PrecompiledHeader.h"

#include "Draft.h"
#include "ManaCostHybrid.h"
#include "CardPrimitive.h"
#include "ManaCost.h"
#include "MTGCard.h"
#include "MTGDeck.h"
#include "WResourceManager.h"
#include "Subtypes.h"
#include "Translate.h"

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <fstream>
#include <set>
#include <sstream>

namespace
{
    struct Learned
    {
        int id;
        signed char value;
    };
    const Learned kLearned[] = {
#include "DraftTable.inc"
        { 0, 0 }
    };
    const int kLearnedCount = sizeof(kLearned) / sizeof(kLearned[0]) - 1;

    //The players at the table. The pictures are those of opponents the game has already
    const char * const kNames[Draft::SEATS] = { "You", "Mira", "Tobin", "Sable", "Orrin", "Juno", "Kessa", "Bram" };
    const int kAvatars[Draft::SEATS] = { 0, 48, 57, 46, 96, 98, 114, 59 };

    const int kCurve[8] = { 1, 2, 6, 5, 4, 3, 2, 1 }; //how many cards of each cost a deck likes to have

    MTGCard * cardOf(int id)
    {
        return MTGCollection()->getCardById(id);
    }

    bool has(const string& text, const char * what)
    {
        return text.find(what) != string::npos;
    }

    //The highest number after "what": "damage:3" -> 3. An X counts as 4
    int amount(const string& text, const char * what)
    {
        int most = 0;
        const size_t length = strlen(what);
        for (size_t at = text.find(what); at != string::npos; at = text.find(what, at + length))
        {
            const char next = at + length < text.size() ? text[at + length] : 0;
            most = std::max(most, isdigit((unsigned char) next) ? atoi(text.c_str() + at + length) : next == 'x' ? 4 : 1);
        }
        return most;
    }

    //What a card does, as the game reads it, in small letters
    string rulesOf(MTGCard * card)
    {
        string text = "target(" + card->data->spellTargetType + ")\n" + card->data->magicText;
        std::transform(text.begin(), text.end(), text.begin(), ::tolower);
        return text;
    }

    bool hitsCreatures(const string& text)
    {
        return has(text, "target(creature") || has(text, "target(anytarget") || has(text, "target(other creature")
            || has(text, "target(*[creature") || has(text, "target(<1>creature") || has(text, "target(<2>creature")
            || has(text, "target(<upto:1>creature") || has(text, "target(<upto:2>creature") || has(text, "target(creature,player");
    }

    //How well it gets rid of a creature: 0 not at all, 10 for good
    int killing(const string& text)
    {
        if (!hitsCreatures(text))
            return has(text, "all(creature") && (has(text, "destroy") || has(text, "damage:") || has(text, "bury")) ? 7 : 0;
        if (has(text, "|mybattlefield)") && !has(text, "|opponentbattlefield)") && !has(text, "fight"))
            return 0;
        if (has(text, "destroy") || has(text, "bury") || has(text, "moveto(exile)") || has(text, "moveto(removedfromgame)"))
            return 10;
        if (has(text, "damage:"))
            return std::min(10, 3 + 2 * amount(text, "damage:"));
        if (has(text, "cantattack") || has(text, "doesnotuntap") || has(text, "cantuntap"))
            return 8;
        if (has(text, "fight") || has(text, "dynamicability"))
            return 7;
        if (has(text, "-3/-3") || has(text, "-4/-4") || has(text, "-5/-5") || has(text, "-x/-x"))
            return 9;
        if (has(text, "-2/-2"))
            return 7;
        if (has(text, "-1/-1"))
            return 4;
        if (has(text, "moveto(myhand)") || has(text, "moveto(ownerhand)") || has(text, "moveto(hand)"))
            return 3;
        return 0;
    }

    int costOf(MTGCard * card)
    {
        return card->data->getManaCost()->getConvertedCost();
    }

    bool isLand(MTGCard * card)
    {
        return card->data->hasType(Subtypes::TYPE_LAND);
    }

    //A fixed number for a player and a card: two players never see quite the same card
    int hash(unsigned int a, unsigned int b)
    {
        unsigned int h = a * 2654435761u ^ (b * 40503u + 977u);
        h ^= h >> 13;
        h *= 1274126177u;
        return (int) ((h >> 16) & 0x7fff);
    }

    void writeList(std::ostream& out, const char * name, const vector<int>& list)
    {
        out << name << "=";
        for (size_t i = 0; i < list.size(); ++i)
            out << (i ? "," : "") << list[i];
        out << "\n";
    }

    vector<int> readList(const string& text)
    {
        vector<int> list;
        std::istringstream in(text);
        string part;
        while (std::getline(in, part, ','))
            if (part.size())
                list.push_back(atoi(part.c_str()));
        return list;
    }
}

/*---------------- DraftDeck -----------------*/

DraftDeck::DraftDeck()
{
    for (int i = 0; i < 6; ++i)
        lands[i] = 0;
}

int DraftDeck::landCount() const
{
    int count = 0;
    for (int i = 1; i < 6; ++i)
        count += lands[i];
    return count;
}

/*---------------- DraftBrain -----------------*/

DraftBrain::DraftBrain() :
    removal(100), creature(100), evasion(100), rarity(100), settle(100), settledAt(12), creatures(16), lands(17), taste(4), curve(4), learned(200)
{
}

void DraftBrain::read(const string& text)
{
    std::istringstream in(text);
    string part;
    while (std::getline(in, part, ','))
    {
        const size_t at = part.find('=');
        const string name = part.substr(0, at);
        const int value = at == string::npos ? 0 : atoi(part.c_str() + at + 1);
        if (name == "removal") removal = value;
        else if (name == "creature") creature = value;
        else if (name == "evasion") evasion = value;
        else if (name == "rarity") rarity = value;
        else if (name == "settle") settle = value;
        else if (name == "settledAt") settledAt = value;
        else if (name == "creatures") creatures = value;
        else if (name == "lands") lands = value;
        else if (name == "taste") taste = value;
        else if (name == "curve") curve = value;
        else if (name == "learned") learned = value;
    }
}

bool DraftBrain::isCreature(MTGCard * card)
{
    return card->data->hasType(Subtypes::TYPE_CREATURE);
}

bool DraftBrain::isRemoval(MTGCard * card)
{
    return !isCreature(card) && killing(rulesOf(card)) >= 7;
}

bool DraftBrain::fits(MTGCard * card, int one, int two)
{
    ManaCost * cost = card->data->getManaCost();
    for (int i = 1; i < 6; ++i)
        if (i != one && i != two && cost->getCost(i) > 0)
            return false;
    for (unsigned int i = 0; ManaCostHybrid * hybrid = cost->getHybridCost(i); ++i)
        if (hybrid->color1 != one && hybrid->color1 != two && hybrid->color2 != one && hybrid->color2 != two
            && hybrid->color1 && hybrid->color2)
            return false;
    return true;
}

//About 30 is an ordinary card, 50 a very good one, 10 one that nobody wants
int DraftBrain::score(MTGCard * card) const
{
    std::map<int, int>::iterator known = mScores.find(card->getMTGId());
    if (known != mScores.end())
        return known->second;

    CardPrimitive * data = card->data;
    const string text = rulesOf(card);
    const int cost = costOf(card);
    const int kills = killing(text);
    int value = 0;
    if (isLand(card))
        value = data->hasType(Subtypes::TYPE_BASIC) ? -20 : 8;
    else if (isCreature(card))
    {
        const int power = std::max(0, std::min(9, data->getPower())), toughness = std::max(0, std::min(9, data->getToughness()));
        //what it is, against what its cost should buy; large ones win games, those that cost too much stay in the hand
        int body = 4 * power + 3 * toughness - 7 * cost + 2 * std::min(cost, 6) + (power ? 0 : -8);
        if (cost > 6) body -= 5 * (cost - 6);
        int air = 0;
        if (data->basicAbilities[Constants::FLYING]) air += 5 + 2 * power;
        if (data->basicAbilities[Constants::UNBLOCKABLE] || data->basicAbilities[Constants::SHADOW]) air += 4 + 2 * power;
        if (data->basicAbilities[Constants::FEAR] || data->basicAbilities[Constants::INTIMIDATE]) air += 2 + 2 * power;
        if (data->basicAbilities[Constants::TRAMPLE]) air += power / 2;
        if (data->basicAbilities[Constants::FIRSTSTRIKE]) air += 4;
        if (data->basicAbilities[Constants::DOUBLESTRIKE]) air += 4 + 2 * power;
        if (data->basicAbilities[Constants::DEATHTOUCH]) air += 6;
        if (data->basicAbilities[Constants::LIFELINK]) air += 2 + power;
        if (data->basicAbilities[Constants::HASTE]) air += 2;
        if (data->basicAbilities[Constants::VIGILANCE]) air += 2;
        if (data->basicAbilities[Constants::REACH]) air += 2;
        if (data->basicAbilities[Constants::DEFENDER]) air -= 9;
        if (data->basicAbilities[Constants::CANTATTACK]) air -= 9;
        if (data->basicAbilities[Constants::CANTBLOCK]) air -= 3;
        value = 28 + body * creature / 100 + air * evasion / 100 + kills * 13 * removal / 1000;
        if (has(text, "draw:")) value += 5;
        if (has(text, "token(")) value += 6;
        if (has(text, "lord(")) value += 4;
    }
    else
    {
        const bool aura = has(text, "target(") && data->hasSubtype("aura");
        if (kills)
            value = 14 + kills * 34 * removal / 1000 - std::max(0, cost - 3) * 2;
        else if (data->hasType("planeswalker"))
            value = 44;
        else if (has(text, "token("))
            value = 30 - std::max(0, cost - 4) * 2;
        else if (has(text, "draw:"))
            value = 16 + 5 * std::min(4, amount(text, "draw:")) - 2 * std::max(0, cost - 2);
        else if (data->hasSubtype("equipment"))
            value = 22;
        else if (aura)
            value = 14;
        else if (has(text, "fizzle"))
            value = 13;
        else if (hitsCreatures(text))
            value = 16;
        else
            value = 11;
    }
    const char rare = card->getRarity();
    value += (rare == Constants::RARITY_R || rare == Constants::RARITY_M ? 3 : rare == Constants::RARITY_U ? 1 : 0) * rarity / 100;

    if (learned)
    {
        int low = 0, high = kLearnedCount;
        while (low < high)
        {
            const int middle = (low + high) / 2;
            if (kLearned[middle].id < card->getMTGId()) low = middle + 1;
            else high = middle;
        }
        if (low < kLearnedCount && kLearned[low].id == card->getMTGId())
            value += kLearned[low].value * learned / 100;
    }
    mScores[card->getMTGId()] = value;
    return value;
}

size_t DraftBrain::pick(const vector<int>& pack, const vector<int>& taken, unsigned int player) const
{
    //the colours so far: the good cards count, not the number of cards
    int pull[6] = { 0, 0, 0, 0, 0, 0 };
    int nbCreatures = 0, nbCards = 0;
    for (size_t i = 0; i < taken.size(); ++i)
    {
        MTGCard * card = cardOf(taken[i]);
        if (!card || isLand(card))
            continue;
        ++nbCards;
        if (isCreature(card)) ++nbCreatures;
        const int worth = std::max(1, score(card) - 20);
        for (int color = 1; color < 6; ++color)
            if (card->data->hasColor(color))
                pull[color] += worth;
    }
    int one = 0, two = 0;
    for (int color = 1; color < 6; ++color)
    {
        if (!one || pull[color] > pull[one]) { two = one; one = color; }
        else if (!two || pull[color] > pull[two]) two = color;
    }
    const int picks = (int) taken.size();

    size_t best = 0;
    int most = -100000;
    for (size_t i = 0; i < pack.size(); ++i)
    {
        MTGCard * card = cardOf(pack[i]);
        if (!card)
            continue;
        int value = 10 * score(card) + (taste ? hash(player, pack[i]) % (20 * taste + 1) - 10 * taste : 0);
        int colors = 0, weakest = 1000000;
        for (int color = 1; color < 6; ++color)
            if (card->data->hasColor(color))
            {
                ++colors;
                weakest = std::min(weakest, pull[color]);
            }
        if (colors && picks)
        {
            if (picks >= settledAt)
            {
                if (!fits(card, one, two))
                    value -= 3 * settle;
            }
            else //a card of a colour the player has already is worth more, the more so the later it is
                value += settle * std::min(picks, 8) * weakest / (6 * std::max(1, pull[one]));
        }
        if (colors > 1 && picks < settledAt)
            value -= 40 * (colors - 1); //it closes doors
        //late in the draft a deck needs creatures more than it needs another trick
        if (picks > 15 && isCreature(card) && nbCreatures * 23 < creatures * nbCards)
            value += 60;
        if (value > most)
        {
            most = value;
            best = i;
        }
    }
    return best;
}

DraftDeck DraftBrain::build(const vector<int>& pool, int * strength) const
{
    DraftDeck best;
    int most = -1000000;
    for (int one = 1; one < 6; ++one)
        for (int two = one + 1; two < 6; ++two)
        {
            vector<MTGCard *> left;
            for (size_t i = 0; i < pool.size(); ++i)
            {
                MTGCard * card = cardOf(pool[i]);
                if (card && !isLand(card) && fits(card, one, two))
                    left.push_back(card);
            }
            DraftDeck deck;
            int worth = 0, nbCreatures = 0, total = 0, symbols[6] = { 0, 0, 0, 0, 0, 0 };
            int costs[8] = { 0, 0, 0, 0, 0, 0, 0, 0 };
            const int spells = DraftDeck::SIZE - lands;
            while ((int) deck.cards.size() < spells && left.size())
            {
                size_t next = 0;
                int highest = -1000000;
                for (size_t i = 0; i < left.size(); ++i)
                {
                    const int cost = std::min(7, costOf(left[i]));
                    int value = score(left[i]) - curve * std::max(0, costs[cost] + 1 - kCurve[cost]);
                    if (isCreature(left[i]))
                        value += nbCreatures < creatures ? 6 : -4;
                    if (value > highest)
                    {
                        highest = value;
                        next = i;
                    }
                }
                MTGCard * card = left[next];
                left.erase(left.begin() + next);
                deck.cards.push_back(card->getMTGId());
                worth += highest;
                total += costOf(card);
                ++costs[std::min(7, costOf(card))];
                if (isCreature(card)) ++nbCreatures;
                ManaCost * cost = card->data->getManaCost();
                for (int color = 1; color < 6; ++color)
                    symbols[color] += 2 * cost->getCost(color);
                for (unsigned int i = 0; ManaCostHybrid * hybrid = cost->getHybridCost(i); ++i)
                {
                    if (hybrid->color1 == one || hybrid->color2 == one) ++symbols[one];
                    if (hybrid->color1 == two || hybrid->color2 == two) ++symbols[two];
                }
            }
            worth -= 40 * (spells - (int) deck.cards.size());
            if (worth <= most)
                continue;
            most = worth;

            int count = DraftDeck::SIZE - (int) deck.cards.size();
            //a very cheap deck does with one land less, a very expensive one wants one more
            const int nb = std::max(1, (int) deck.cards.size());
            if (count == lands && total * 10 < nb * 24 && left.size())
            {
                size_t next = 0;
                for (size_t i = 1; i < left.size(); ++i)
                    if (score(left[i]) > score(left[next])) next = i;
                deck.cards.push_back(left[next]->getMTGId());
                --count;
            }
            else if (count == lands && total * 10 > nb * 37)
            {
                deck.cards.pop_back(); //the last one taken is the weakest
                ++count;
            }
            const int all = symbols[one] + symbols[two];
            int first = all ? (count * symbols[one] + all / 2) / all : (count + 1) / 2;
            const int least = std::min(6, count / 2);
            if (symbols[one] && first < least) first = least;
            if (symbols[two] && count - first < least) first = count - least;
            deck.lands[one] = first;
            deck.lands[two] = count - first;
            best = deck;
        }
    if (strength)
        *strength = most;
    return best;
}

/*---------------- Draft -----------------*/

const Draft::Set Draft::kSets[] =
{
#include "DraftSets.inc"
};
const int Draft::kSetCount = sizeof(Draft::kSets) / sizeof(Draft::kSets[0]);

Draft::Draft() :
    stage(NONE), round(0), pick(0), kept(false), opened(0), prizes(0), mSeed(1), mState(1), mChosen(false), mDealt(false)
{
    seatBrain[0] = seatBrain[1] = NULL;
    for (int i = 0; i < DUELS; ++i)
    {
        foes[i] = i + 1;
        results[i] = 0;
    }
    for (int i = 0; i < SEATS; ++i)
        mChoice[i] = foils[i] = mNextFoils[i] = 0;
    for (int i = 0; i < 6; ++i)
        mBasics[i] = 0;
}

unsigned int Draft::random(unsigned int below)
{
    mState = mState * 1103515245u + 12345u;
    const unsigned int high = (mState >> 16) & 0x7fff;
    return below ? high % below : 0;
}

namespace
{
    bool byId(MTGCard * a, MTGCard * b)
    {
        return a->getMTGId() < b->getMTGId();
    }
}

//The cards a pack of this set can hold: one printing of each, no basic lands, no tokens
void Draft::readSet()
{
    if (mPooled == set)
        return;
    mPooled = set;
    for (int i = 0; i < 4; ++i)
        mPool[i].clear();
    const int number = setlist[set];
    for (int i = 0; i < 6; ++i)
        mBasics[i] = 0;
    if (number < 0)
        return;
    static const char * const lands[] = { "", "Forest", "Island", "Mountain", "Swamp", "Plains" };
    const int plain = setlist["10E"];
    MTGAllCards * all = MTGCollection();
    vector<MTGCard *> cards;
    for (map<int, MTGCard *>::iterator it = all->collection.begin(); it != all->collection.end(); ++it)
    {
        MTGCard * card = it->second;
        if (!card || !card->data || (card->setId != number && card->setId != plain))
            continue;
        if (card->getRarity() == Constants::RARITY_L)
        {
            for (int color = 1; color < 6; ++color)
                if ((!mBasics[color] || card->setId == number) && card->data->name == lands[color])
                    mBasics[color] = card->getMTGId();
        }
        else if (card->setId == number)
            cards.push_back(card);
    }
    std::sort(cards.begin(), cards.end(), byId);
    std::set<string> names;
    for (size_t i = 0; i < cards.size(); ++i)
    {
        CardPrimitive * data = cards[i]->data;
        const char rare = cards[i]->getRarity();
        const int place = rare == Constants::RARITY_C ? 0 : rare == Constants::RARITY_U ? 1 : rare == Constants::RARITY_R ? 2 : rare == Constants::RARITY_M ? 3 : -1;
        if (place < 0 || cards[i]->getMTGId() <= 0 || data->hasType(Subtypes::TYPE_BASIC) || data->hasType("nothing")
            || data->magicText.find("reveal:") != string::npos //the computer players can get stuck on these
            || !names.insert(data->name).second)
            continue;
        mPool[place].push_back(cards[i]->getMTGId());
    }
}

vector<int> Draft::makePack()
{
    readSet();
    vector<int> pack;
    for (int slot = 0; slot < PACK; ++slot)
    {
        int place = slot ? slot < 4 ? 1 : 0 : mPool[3].size() && !random(8) ? 3 : 2;
        while (place > 0 && mPool[place].empty())
            --place;
        if (mPool[place].empty())
            break;
        int id = 0;
        for (int tries = 0; tries < 20; ++tries)
        {
            id = mPool[place][random((unsigned int) mPool[place].size())];
            if (std::find(pack.begin(), pack.end(), id) == pack.end())
                break;
        }
        pack.push_back(id);
    }
    return pack;
}

vector<int> Draft::makeStack(const string& setId, unsigned int seed, int count)
{
    vector<int> stack;
    set = setId;
    mState = seed ? seed : 1;
    random(1);
    readSet();
    if (mPool[0].size() < PACK || mPool[1].size() < 3)
        return stack;
    for (int i = 0; i < count; ++i)
    {
        const vector<int> pack = makePack();
        stack.insert(stack.end(), pack.begin(), pack.end());
    }
    for (size_t i = stack.size(); i > 1; --i)
        std::swap(stack[i - 1], stack[random((unsigned int) i)]);
    return stack;
}

//One pack in six has a foil, as in the shop. Which one is read from the state of the dice without throwing them: the cards of the
//packs stay the same as before there were foils
void Draft::deal(vector<int> * to, int * foil)
{
    for (int i = 0; i < SEATS; ++i)
    {
        to[i] = makePack();
        unsigned int hash = (mState ^ (mState >> 15)) * 2654435761u;
        hash = (hash ^ (hash >> 13)) * 1274126177u;
        hash ^= hash >> 16;
        foil[i] = to[i].size() && hash % 6 == 0 ? to[i][hash / 6 % to[i].size()] : 0;
    }
}

bool Draft::start(const string& setId, unsigned int seed)
{
    *this = Draft();
    set = setId;
    mSeed = mState = seed ? seed : 1;
    random(1);
    readSet();
    if (mPool[0].size() < PACK || mPool[1].size() < 3)
        return false;
    deal(packs, foils);
    stage = PICKING;
    return true;
}

//The others choose before the player does: their packs do not depend on it, and so the next pack is known early
void Draft::chooseOthers()
{
    if (mChosen)
        return;
    for (int i = 1; i < SEATS; ++i)
        mChoice[i] = brainOf(i).pick(packs[i], picks[i], mSeed + i);
    mChosen = true;
}

int Draft::from() const
{
    return round == 1 ? 1 : SEATS - 1; //to the left, to the right, to the left
}

vector<int> Draft::nextPack()
{
    if (stage != PICKING)
        return vector<int>();
    if (packs[0].size() > 1)
    {
        chooseOthers();
        vector<int> next = packs[from()];
        if (next.size())
            next.erase(next.begin() + mChoice[from()]);
        return next;
    }
    if (round + 1 >= ROUNDS)
        return vector<int>();
    if (!mDealt)
    {
        deal(mNext, mNextFoils);
        mDealt = true;
    }
    return mNext[0];
}

void Draft::take(size_t index)
{
    if (stage != PICKING || index >= packs[0].size())
        return;
    chooseOthers();
    mChoice[0] = index;
    for (int i = 0; i < SEATS; ++i)
        if (mChoice[i] < packs[i].size())
        {
            const int card = packs[i][mChoice[i]];
            picks[i].push_back(card);
            if (card == foils[i])
            {
                if (!i) foilPicks.push_back(card);
                foils[i] = 0;
            }
            packs[i].erase(packs[i].begin() + mChoice[i]);
        }
    mChosen = false;
    ++pick;
    if (packs[0].size())
    {
        vector<int> moved[SEATS];
        int movedFoils[SEATS];
        for (int i = 0; i < SEATS; ++i)
        {
            moved[i].swap(packs[(i + from()) % SEATS]);
            movedFoils[i] = foils[(i + from()) % SEATS];
        }
        for (int i = 0; i < SEATS; ++i)
        {
            packs[i].swap(moved[i]);
            foils[i] = movedFoils[i];
        }
        return;
    }
    if (round + 1 < ROUNDS)
    {
        if (!mDealt)
            deal(mNext, mNextFoils);
        mDealt = false;
        for (int i = 0; i < SEATS; ++i)
        {
            packs[i].swap(mNext[i]);
            mNext[i].clear();
            foils[i] = mNextFoils[i];
            mNextFoils[i] = 0;
        }
        ++round;
        pick = 0;
        return;
    }
    stage = BUILDING;
    autoBuild();
    chooseFoes();
}

void Draft::autoBuild()
{
    deck = brain.build(picks[0]);
}

//Three of the seven, the one with the weakest deck first
void Draft::chooseFoes()
{
    vector<std::pair<int, int> > others;
    for (int i = 1; i < SEATS; ++i)
    {
        int strength = 0;
        brain.build(picks[i], &strength);
        others.push_back(std::make_pair(strength, i));
    }
    while (others.size() > DUELS)
        others.erase(others.begin() + random((unsigned int) others.size()));
    std::sort(others.begin(), others.end());
    for (int i = 0; i < DUELS; ++i)
        foes[i] = others[i].second;
}

int Draft::duel() const
{
    for (int i = 0; i < DUELS; ++i)
        if (!results[i])
            return i;
    return DUELS;
}

int Draft::wins() const
{
    return (int) std::count(results, results + DUELS, 1);
}

string Draft::foeName(int seat) const
{
    return seat >= 0 && seat < SEATS ? kNames[seat] : "";
}

string Draft::foeAvatar(int seat) const
{
    char name[32];
    snprintf(name, sizeof(name), "avatar%i.jpg", kAvatars[seat >= 0 && seat < SEATS ? seat : 0]);
    return name;
}

int Draft::basicLand(int color)
{
    readSet();
    return color < 1 || color > 5 ? 0 : mBasics[color];
}

MTGDeck * Draft::makeDeck(const DraftDeck& from, const string& name)
{
    MTGDeck * made = NEW MTGDeck(MTGCollection());
    made->meta_name = name;
    for (size_t i = 0; i < from.cards.size(); ++i)
        made->add(from.cards[i]);
    for (int color = 1; color < 6; ++color)
        for (int i = 0; i < from.lands[color]; ++i)
            made->add(basicLand(color));
    return made;
}

bool Draft::save(const string& file) const
{
    std::ostringstream out;
    out << "draft=1\nset=" << set << "\nstage=" << (int) stage << "\nround=" << round << "\npick=" << pick
        << "\nseed=" << mSeed << "\nstate=" << mState << "\nkept=" << (kept ? 1 : 0) << "\nprizes=" << prizes << "\nopened=" << opened << "\n";
    writeList(out, "foils", vector<int>(foils, foils + SEATS));
    writeList(out, "foilstaken", foilPicks);
    if (mDealt)
        writeList(out, "foilsnext", vector<int>(mNextFoils, mNextFoils + SEATS));
    writeList(out, "foes", vector<int>(foes, foes + DUELS));
    writeList(out, "results", vector<int>(results, results + DUELS));
    writeList(out, "deck", deck.cards);
    writeList(out, "lands", vector<int>(deck.lands, deck.lands + 6));
    for (int i = 0; i < SEATS; ++i)
    {
        char name[16];
        snprintf(name, sizeof(name), "pack%i", i);
        writeList(out, name, packs[i]);
        snprintf(name, sizeof(name), "picks%i", i);
        writeList(out, name, picks[i]);
        if (mDealt)
        {
            snprintf(name, sizeof(name), "next%i", i);
            writeList(out, name, mNext[i]);
        }
    }
    out << "end=1\n";

    //written beside the old one first: a PSP that is switched off in the middle keeps the draft
    JFileSystem * files = JFileSystem::GetInstance();
    const string beside = file + ".tmp";
    std::ofstream stream;
    if (!files->openForWrite(stream, beside))
        return false;
    stream << out.str();
    stream.close();
    if (stream.fail())
        return false;
    files->Rename(beside, file);
    return true;
}

bool Draft::load(const string& file)
{
    string contents;
    if (!JFileSystem::GetInstance()->readIntoString(file, contents))
        return false;
    *this = Draft();
    std::istringstream in(contents);
    string line;
    bool whole = false;
    while (std::getline(in, line))
    {
        if (line.size() && line[line.size() - 1] == '\r') line.erase(line.size() - 1);
        const size_t at = line.find('=');
        if (at == string::npos)
            continue;
        const string name = line.substr(0, at), value = line.substr(at + 1);
        const int number = atoi(value.c_str());
        if (name == "set") set = value;
        else if (name == "stage") stage = number > NONE && number <= FINISHED ? (Stage) number : NONE;
        else if (name == "round") round = number;
        else if (name == "pick") pick = number;
        else if (name == "seed") mSeed = (unsigned int) strtoul(value.c_str(), NULL, 10);
        else if (name == "state") mState = (unsigned int) strtoul(value.c_str(), NULL, 10);
        else if (name == "kept") kept = number != 0;
        else if (name == "prizes") prizes = std::max(0, std::min((int) DUELS, number));
        else if (name == "opened") opened = number;
        else if (name == "end") whole = true;
        else
        {
            const vector<int> list = readList(value);
            if (name == "foes" || name == "results")
            {
                for (size_t i = 0; i < DUELS && i < list.size(); ++i)
                    if (name == "results") results[i] = std::max(-1, std::min(1, list[i]));
                    else foes[i] = std::max(1, std::min(SEATS - 1, list[i]));
            }
            else if (name == "foilstaken") foilPicks = list;
            else if (name == "foils" || name == "foilsnext")
            {
                for (size_t i = 0; i < SEATS && i < list.size(); ++i)
                    (name == "foils" ? foils : mNextFoils)[i] = list[i];
            }
            else if (name == "deck") deck.cards = list;
            else if (name == "lands")
            {
                for (size_t i = 0; i < 6 && i < list.size(); ++i)
                    deck.lands[i] = std::max(0, std::min((int) MAX_COPIES, list[i]));
            }
            else
            {
                const int seat = name[name.size() - 1] - '0';
                if (seat < 0 || seat >= SEATS)
                    continue;
                if (name.compare(0, 4, "pack") == 0) packs[seat] = list;
                else if (name.compare(0, 5, "picks") == 0) picks[seat] = list;
                else if (name.compare(0, 4, "next") == 0) { mNext[seat] = list; mDealt = true; }
            }
        }
    }
    //a file that was cut short, or packs that do not go together, cannot be continued
    bool good = whole && stage != NONE && setlist[set] >= 0 && round >= 0 && round < ROUNDS;
    for (int i = 0; good && i < SEATS; ++i)
        good = packs[i].size() == packs[0].size() && picks[i].size() == picks[0].size();
    if (good && stage == PICKING)
        good = !packs[0].empty();
    for (int i = 0; good && i < SEATS; ++i)
        for (size_t c = 0; good && c < packs[i].size(); ++c)
            good = cardOf(packs[i][c]) != NULL;
    for (size_t c = 0; good && c < picks[0].size(); ++c)
        good = cardOf(picks[0][c]) != NULL;
    if (!good)
        *this = Draft();
    return good;
}

void Draft::remove(const string& file)
{
    JFileSystem::GetInstance()->Remove(file);
}
