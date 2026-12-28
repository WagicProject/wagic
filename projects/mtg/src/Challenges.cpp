#include "PrecompiledHeader.h"

#include "Challenges.h"
#include "DeckManager.h"
#include "DeckMetaData.h"
#include "GameObserver.h"
#include "GameOptions.h"
#include "MTGDeck.h"
#include "PanelLook.h"
#include "Subtypes.h"

namespace
{
    //How hard each computer deck is to beat, measured
    struct Measured
    {
        unsigned char wins, fast, usual, slow, life, highLife, hit, bigHit, kills;
    };
    const Measured kDecks[] = {
#include "ChallengeTable.inc"
    };
    const int kMeasured = sizeof(kDecks) / sizeof(kDecks[0]);

    const int kSave = 2; //the lines of the old challenges begin with something else
    const char * const kColors[] = { "", "green", "blue", "red", "black", "white" };

    int between(int low, int value, int high)
    {
        return std::max(low, std::min(value, high));
    }

    string numbers(const char * text, int one, int two = 0)
    {
        char line[200];
        snprintf(line, sizeof(line), _(text).c_str(), one, two);
        return line;
    }

    string plural(const string& tribe)
    {
        const string word = _(tribe);
        if (word != tribe || word.empty())
            return word; //another language
        const size_t n = word.size();
        if (n > 3 && word.substr(n - 3) == "olf") return word.substr(0, n - 1) + "ves";
        if (word == "Elf" || word == "Dwarf") return word.substr(0, n - 1) + "ves";
        if (n > 3 && word.substr(n - 3) == "man" && word != "Human" && word != "Shaman") return word.substr(0, n - 3) + "men";
        if (word == "Merfolk" || word == "Fish" || word == "Sheep") return word;
        if (word[n - 1] == 'y' && n > 1 && !strchr("aeiou", word[n - 2])) return word.substr(0, n - 1) + "ies";
        if (word[n - 1] == 's' || word[n - 1] == 'x' || (n > 1 && word[n - 1] == 'h' && strchr("cs", word[n - 2]))) return word + "es";
        return word + "s";
    }

    string opponentFile(int id)
    {
        std::ostringstream file;
        file << "ai/baka/deck" << id << ".txt";
        return file.str();
    }

    DeckMetaData * opponentDeck(int id)
    {
        DeckMetaData * deck = DeckManager::GetInstance()->getDeckMetaDataByFilename(opponentFile(id), true);
        if (!deck || deck->isCommanderDeck())
            return NULL;
        const vector<int> needed = deck->getUnlockRequirements();
        for (size_t i = 0; i < needed.size(); ++i)
            if (!options[needed[i]].number)
                return NULL;
        return deck;
    }

    bool weaker(int a, int b)
    {
        return kDecks[a - 1].wins != kDecks[b - 1].wins ? kDecks[a - 1].wins < kDecks[b - 1].wins : a < b;
    }

    int oneOf(const vector<int>& some)
    {
        return some[rand() % some.size()];
    }
}

/*---------------- CardFacts -----------------*/

CardFacts::CardFacts(MTGDeck * deck, bool withTribes) :
    cards(0), colorless(0), notCommon(0), spells(0)
{
    memset(mono, 0, sizeof(mono));
    memset(creatures, 0, sizeof(creatures));
    memset(commons, 0, sizeof(commons));
    memset(power, 0, sizeof(power));
    if (!deck)
        return;
    map<string, int> seen;
    for (map<int, int>::iterator it = deck->cards.begin(); it != deck->cards.end(); ++it)
    {
        MTGCard * card = it->second > 0 ? deck->getCardById(it->first) : NULL;
        if (!card || !card->data)
            continue;
        CardPrimitive * data = card->data;
        const bool common = card->getRarity() == Constants::RARITY_C;
        if (data->hasType(Subtypes::TYPE_LAND))
        {
            if (!common && !data->hasType(Subtypes::TYPE_BASIC))
                notCommon += it->second;
            continue;
        }
        int& had = seen[data->name];
        const int nb = std::min(4 - had, it->second);
        if (nb <= 0)
            continue;
        had += nb;
        cards += nb;
        int color = 0, colors = 0;
        for (int i = 1; i < 6; ++i)
            if (data->hasColor(i))
            {
                color = i;
                ++colors;
            }
        const bool creature = data->hasType(Subtypes::TYPE_CREATURE);
        if (!common)
            notCommon += nb;
        if (!colors)
            colorless += nb;
        else if (colors == 1)
        {
            mono[color] += nb;
            if (creature) creatures[color] += nb;
            if (common) commons[color] += nb;
        }
        if (data->hasType(Subtypes::TYPE_INSTANT) || data->hasType(Subtypes::TYPE_SORCERY))
            spells += nb;
        if (!creature)
            continue;
        for (int p = 0; p <= MAX_HIT && p <= data->getPower(); ++p)
            power[p] += nb;
        if (!withTribes)
            continue;
        for (size_t i = 0; i < data->types.size(); ++i)
            if (MTGAllCards::isSubtypeOfType(data->types[i], Subtypes::TYPE_CREATURE))
            {
                vector<int>& tribe = tribes[MTGAllCards::findType(data->types[i])];
                if (tribe.empty())
                    tribe.resize(6);
                tribe[0] += nb;
                if (colors == 1)
                    tribe[color] += nb;
            }
    }
}

int CardFacts::inTwoColors(const int * counts) const
{
    int best = 0;
    for (int a = 1; a < 6; ++a)
        for (int b = a + 1; b < 6; ++b)
            best = std::max(best, counts[a] + counts[b]);
    return best;
}

/*---------------- Challenge -----------------*/

string Challenge::levelName() const
{
    return _(level == EASY ? "Easy" : level == MEDIUM ? "Medium" : "Hard");
}

int Challenge::reward() const
{
    return level == EASY ? 400 : level == MEDIUM ? 900 : 2000;
}

string Challenge::text() const
{
    if (kind == SPELLS)
        return numbers("Cast %i instants or sorceries.", goal);
    if (kind == KILLS)
        return numbers("Kill %i enemy creatures.", goal);
    string line;
    switch (kind)
    {
    case SPEED: line = numbers("Beat %%s by your turn %i.", goal); break;
    case SAFE: line = numbers("Beat %%s and never fall below %i life.", goal); break;
    case HIT: line = numbers("Beat %%s and land a single hit of %i damage.", goal); break;
    case COLOR: line = _("Beat %s with a deck that is only ") + _(kColors[between(1, atoi(what.c_str()), 5)]) + "."; break;
    case COMMONS: line = _("Beat %s with a deck of only commons."); break;
    default: line = numbers("Beat %%s with %i ", goal) + plural(what) + _(" in your deck."); break;
    }
    DeckMetaData * deck = DeckManager::GetInstance()->getDeckMetaDataByFilename(opponentFile(opponent), true);
    return PanelLook::with(line, deck ? _(deck->getName()) : "?");
}

string Challenge::hint() const
{
    switch (kind)
    {
    case SPEED: return _("Only your own turns count.");
    case SAFE: return _("Fall below it once and it is missed.");
    case HIT: return _("One creature or one spell, at the player.");
    case COLOR: return _("Any land and any colorless card is fine.");
    case COMMONS: return _("Basic lands are fine.");
    case TRIBE: return _("The rest of the deck is up to you.");
    default: return _("Over as many duels as you like, won or lost.");
    }
}

bool Challenge::fits(const string& deckFile) const
{
    if (!needsDeck())
        return true;
    MTGDeck deck(deckFile, MTGCollection());
    if (kind == TRIBE)
    {
        int count = 0;
        for (map<int, int>::iterator it = deck.cards.begin(); it != deck.cards.end(); ++it)
        {
            MTGCard * card = deck.getCardById(it->first);
            if (card && card->data && card->data->hasType(what))
                count += it->second;
        }
        return count >= goal;
    }
    CardFacts facts(&deck, false);
    if (kind == COMMONS)
        return facts.cards && !facts.notCommon;
    const int own = facts.mono[between(1, atoi(what.c_str()), 5)];
    return own && own + facts.colorless == facts.cards;
}

int Challenge::counted(GameObserver * game) const
{
    const int now = !counts() || !game || game->facts.counted ? 0 : kind == SPELLS ? game->facts.spells[0] : game->facts.kills[0];
    return std::min(goal, done + now);
}

Challenge::State Challenge::state(GameObserver * game) const
{
    switch (kind)
    {
    case SPEED: return game->turn / 2 + 1 > goal ? MISSED : READY;
    case SAFE: return game->facts.lowestLife[0] < goal ? MISSED : READY;
    case HIT: return game->facts.biggestHit[0] >= goal ? READY : OPEN;
    case SPELLS:
    case KILLS: return counted(game) >= goal ? WON : OPEN;
    }
    return READY;
}

//As short as it can be: it stands in a corner of the duel
string Challenge::progress(GameObserver * game) const
{
    const State now = state(game);
    switch (kind)
    {
    case SPEED:
        return numbers(now == MISSED ? "Missed: turn %i of %i" : "Turn %i of %i", game->turn / 2 + 1, goal);
    case SAFE:
        if (now == MISSED)
            return numbers("Missed: %i life, below %i", std::max(0, game->facts.lowestLife[0]), goal);
        return numbers("Life %i, keep %i", game->players[0]->life, goal);
    case HIT:
        return now == READY ? numbers("Hit for %i. Now win!", game->facts.biggestHit[0]) : numbers("Best hit %i of %i", game->facts.biggestHit[0], goal);
    case SPELLS:
        return now == WON ? _("Challenge won!") : numbers("Spells %i of %i", counted(game), goal);
    case KILLS:
        return now == WON ? _("Challenge won!") : numbers("Kills %i of %i", counted(game), goal);
    }
    return _("Right deck. Now win!");
}

string Challenge::result(GameObserver * game, bool won) const
{
    if (kind == HIT && won)
        return numbers("your best hit was %i of %i.", game->facts.biggestHit[0], goal);
    if (kind == SPEED && state(game) == MISSED)
        return numbers("you needed %i turns, not %i.", game->turn / 2 + 1, goal);
    if (kind == SAFE && state(game) == MISSED)
        return numbers("you fell to %i life, below %i.", std::max(0, game->facts.lowestLife[0]), goal);
    return _("still open. Try again!");
}

/*---------------- ChallengeList -----------------*/

ChallengeList::ChallengeList()
{
    for (int i = 0; i < Challenge::LEVELS; ++i)
        mPlays[i] = false;
    string contents;
    if (!JFileSystem::GetInstance()->readIntoString(options.profileFile(PLAYER_TASKS), contents))
        return;
    std::stringstream stream(contents);
    string line;
    while (std::getline(stream, line))
    {
        if (line.size() && line[line.size() - 1] == '\r')
            line.erase(line.size() - 1);
        const vector<string> parts = split(line, '|');
        if (parts.size() < 9 || parts[0] != "C" || atoi(parts[1].c_str()) != kSave)
            continue;
        Challenge read;
        read.level = atoi(parts[2].c_str());
        read.kind = atoi(parts[3].c_str());
        read.opponent = atoi(parts[4].c_str());
        read.goal = atoi(parts[5].c_str());
        read.done = atoi(parts[6].c_str());
        read.tries = atoi(parts[7].c_str());
        read.what = parts[8];
        if (read.level >= 0 && read.level < Challenge::LEVELS && read.kind >= 0 && read.kind < Challenge::KINDS && read.goal > 0
            && (read.counts() || opponentDeck(read.opponent)))
            all[read.level] = read;
    }
}

void ChallengeList::save() const
{
    std::ofstream file;
    if (!JFileSystem::GetInstance()->openForWrite(file, options.profileFile(PLAYER_TASKS)))
        return;
    file << "# C|format|level|kind|opponent|goal|done|tries|what|\n";
    for (int i = 0; i < Challenge::LEVELS; ++i)
        if (all[i].goal)
            file << "C|" << kSave << "|" << i << "|" << all[i].kind << "|" << all[i].opponent << "|" << all[i].goal << "|" << all[i].done
                << "|" << all[i].tries << "|" << (all[i].what.size() ? all[i].what : "-") << "|\n";
    file.close();
}

bool ChallengeList::complete() const
{
    for (int i = 0; i < Challenge::LEVELS; ++i)
        if (!all[i].goal)
            return false;
    return true;
}

void ChallengeList::fill(const CardFacts& cards)
{
    for (int i = 0; i < Challenge::LEVELS; ++i)
        if (!all[i].goal)
            make(i, cards);
}

void ChallengeList::swap(int level, const CardFacts& cards)
{
    const Challenge old = all[level];
    all[level] = Challenge();
    make(level, cards, &old);
}

//Three different challenges, against three different opponents
bool ChallengeList::isTaken(int level, const Challenge& made, bool sameOpponent) const
{
    for (int i = 0; i < Challenge::LEVELS; ++i)
        if (i != level && all[i].goal && (all[i].kind == made.kind || (!sameOpponent && made.opponent && all[i].opponent == made.opponent)))
            return true;
    return false;
}

void ChallengeList::make(int level, const CardFacts& cards, const Challenge * notThis)
{
    //The opponents the player has, the weakest first: a third of them for each level
    vector<int> opponents;
    const int unlocked = options[Options::CHEATMODEAIDECK].number ? kMeasured : options[Options::AIDECKS_UNLOCKED].number;
    for (int id = 1; id <= kMeasured && id <= unlocked; ++id)
        opponents.push_back(id);
    if (opponents.empty())
        opponents.push_back(1);
    std::sort(opponents.begin(), opponents.end(), weaker);
    const int count = (int) opponents.size();
    const int from = count * level / Challenge::LEVELS, to = std::max(from + 1, count * (level + 1) / Challenge::LEVELS);

    for (int attempt = 0; attempt < 300; ++attempt)
    {
        //A new player has few opponents and few cards: then the opponent may be the same, and at last the challenge too
        const bool strict = attempt < 250, sameOpponent = attempt >= 120;
        Challenge made;
        made.level = level;
        made.kind = attempt < 280 ? rand() % Challenge::KINDS : (int) Challenge::SPEED;
        if (level == Challenge::EASY ? made.needsDeck() : made.counts())
            continue; //the easy one can always be played at once, with any deck
        if (!made.counts())
        {
            made.opponent = opponents[from + rand() % (to - from)];
            if (!opponentDeck(made.opponent))
                continue;
        }
        if (strict && (isTaken(level, made, sameOpponent)
            || (notThis && (made.kind == notThis->kind || (!sameOpponent && made.opponent && made.opponent == notThis->opponent)))))
            continue;
        const Measured& deck = kDecks[std::max(1, made.opponent) - 1];

        switch (made.kind)
        {
        case Challenge::SPEED:
            made.goal = std::max(5, (int) (level == Challenge::EASY ? std::min((int) deck.slow, deck.usual + 2) : level == Challenge::MEDIUM ? deck.usual : deck.fast));
            break;
        case Challenge::SAFE:
            made.goal = std::min(level == Challenge::HARD ? 15 : 12, (int) (level == Challenge::HARD ? deck.highLife : deck.life));
            if (made.goal < 5 || level == Challenge::EASY)
                continue;
            break;
        case Challenge::HIT:
            made.goal = between(5, (level == Challenge::EASY ? deck.hit : deck.bigHit) + (level == Challenge::HARD ? 1 : 0), CardFacts::MAX_HIT);
            while (made.goal > 5 && cards.power[made.goal] < 4)
                --made.goal;
            if (cards.power[made.goal] < 4)
                continue;
            break;
        case Challenge::COLOR:
        {
            vector<int> some;
            for (int i = 1; i < 6; ++i)
                if (cards.mono[i] >= 24 && cards.mono[i] + cards.colorless >= 36 && cards.creatures[i] >= 12)
                    some.push_back(i);
            if (some.empty())
                continue;
            made.goal = 1;
            made.what = string(1, (char) ('0' + oneOf(some)));
            break;
        }
        case Challenge::COMMONS:
            if (cards.inTwoColors(cards.commons) < 40)
                continue;
            made.goal = 1;
            break;
        case Challenge::TRIBE:
        {
            made.goal = level == Challenge::MEDIUM ? 12 : 16;
            vector<string> some;
            for (map<string, vector<int> >::const_iterator it = cards.tribes.begin(); it != cards.tribes.end(); ++it)
                if (cards.inTwoColors(&it->second[0]) >= made.goal + 2)
                    some.push_back(it->first);
            if (some.empty())
                continue;
            made.what = some[rand() % some.size()];
            break;
        }
        case Challenge::SPELLS:
            if (cards.spells < 12)
                continue;
            made.goal = 10;
            break;
        case Challenge::KILLS:
            made.goal = 10;
            break;
        }
        all[level] = made;
        return;
    }
}

void ChallengeList::begin(const string& deckFile, int opponent)
{
    for (int i = 0; i < Challenge::LEVELS; ++i)
        mPlays[i] = all[i].goal && (all[i].counts() || (all[i].opponent == opponent && all[i].fits(deckFile)));
}

//The hardest one that can still be won; else the one that was missed
int ChallengeList::shown(GameObserver * game) const
{
    int counting = -1, missed = -1;
    for (int i = Challenge::LEVELS - 1; i >= 0; --i)
    {
        if (!mPlays[i])
            continue;
        if (all[i].counts())
            counting = i;
        else if (all[i].state(game) != Challenge::MISSED)
            return i;
        else if (missed < 0)
            missed = i;
    }
    return missed >= 0 ? missed : counting;
}

bool ChallengeList::canRetry() const
{
    for (int i = 0; i < Challenge::LEVELS; ++i)
        if (mPlays[i] && !all[i].counts())
            return true;
    return false;
}

vector<Challenge> ChallengeList::finish(GameObserver * game, bool won)
{
    vector<Challenge> result;
    if (!game || game->facts.counted)
        return result;
    for (int i = 0; i < Challenge::LEVELS; ++i)
    {
        if (!mPlays[i])
            continue;
        const Challenge::State state = all[i].state(game);
        all[i].done = all[i].counted(game);
        if (state == Challenge::WON || (won && state == Challenge::READY))
        {
            result.push_back(all[i]);
            all[i] = Challenge();
            mPlays[i] = false;
        }
        else
            ++all[i].tries;
    }
    game->facts.counted = true;
    return result;
}
