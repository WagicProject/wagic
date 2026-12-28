#include "PrecompiledHeader.h"

#include "Winston.h"

#include <cstdlib>
#include <sstream>

using std::string;
using std::vector;

namespace
{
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

    //Every card of the first list is in the second one, as often
    bool isPart(vector<int> some, vector<int> all)
    {
        if (some.size() > all.size())
            return false;
        std::sort(some.begin(), some.end());
        std::sort(all.begin(), all.end());
        return std::includes(all.begin(), all.end(), some.begin(), some.end());
    }
}

Winston::Winston() :
    id(0), first(0), seat(0), lands(6, 0), pays(false), mine(false), given(0), turn(-1), at(0), mNext(0)
{
    wins[0] = wins[1] = 0;
}

bool Winston::begin(unsigned int newId, const string& setId, const vector<int>& cards, int firstPlayer, int mySeat)
{
    *this = Winston();
    if (!newId || cards.size() < PILES || firstPlayer < 0 || firstPlayer > 1 || mySeat < 0 || mySeat > 1)
        return false;
    id = newId;
    set = setId;
    first = turn = firstPlayer;
    seat = mySeat;
    mCards = cards;
    for (int i = 0; i < PILES; ++i)
        piles[i].push_back(draw());
    return true;
}

int Winston::draw()
{
    return mCards[mNext++];
}

int Winston::pileAfter(int pile) const
{
    for (int i = pile + 1; i < PILES; ++i)
        if (piles[i].size())
            return i;
    return -1;
}

void Winston::endTurn()
{
    at = pileAfter(-1);
    turn = at < 0 ? -1 : 1 - turn;
    if (at < 0) at = 0;
}

bool Winston::canLeave() const
{
    return turn >= 0 && (stackSize() || pileAfter(at) >= 0);
}

bool Winston::move(char what)
{
    if (turn < 0 || (what != TAKE && (what != LEAVE || !canLeave())))
        return false;
    mMoves += what;
    if (what == TAKE)
    {
        Event& event = last[turn];
        event.player = turn;
        event.pile = at;
        event.cards = piles[at];
        picks[turn].insert(picks[turn].end(), piles[at].begin(), piles[at].end());
        piles[at].clear();
        if (stackSize())
            piles[at].push_back(draw());
        endTurn();
        return true;
    }
    const int next = pileAfter(at);
    if (stackSize() > (next < 0 ? 1 : 0)) //the very last card goes to the player, not on the pile
        piles[at].push_back(draw());
    if (next >= 0)
    {
        at = next;
        return true;
    }
    Event& event = last[turn];
    event.player = turn;
    event.pile = -1;
    event.cards.assign(1, draw());
    picks[turn].push_back(event.cards[0]);
    endTurn();
    return true;
}

bool Winston::follow(const string& theirMoves)
{
    const size_t common = std::min(mMoves.size(), theirMoves.size());
    if (mMoves.compare(0, common, theirMoves, 0, common) != 0)
        return false;
    while (mMoves.size() < theirMoves.size())
        if (!move(theirMoves[mMoves.size()]))
            return false;
    return true;
}

string Winston::text() const
{
    std::ostringstream out;
    out << "winston=1\nid=" << id << "\nset=" << set << "\nfriend=" << friendName << "\nfirst=" << first << "\nseat=" << seat
        << "\npays=" << (pays ? 1 : 0) << "\nmine=" << (mine ? 1 : 0) << "\ngiven=" << given << "\nwins=" << wins[0] << "," << wins[1] << "\n";
    writeList(out, "cards", mCards);
    out << "moves=" << mMoves << "\n";
    writeList(out, "deck", deck);
    writeList(out, "lands", lands);
    out << "end=1\n";
    return out.str();
}

bool Winston::read(const string& text)
{
    unsigned int newId = 0;
    string setId, name, played;
    int begins = -1, sits = -1, gave = 0;
    bool wants = false, keeps = false, whole = false;
    vector<int> cards, made, basics, won;
    std::istringstream in(text);
    string line;
    while (std::getline(in, line))
    {
        if (line.size() && line[line.size() - 1] == '\r') line.erase(line.size() - 1);
        const size_t equal = line.find('=');
        if (equal == string::npos)
            continue;
        const string key = line.substr(0, equal), value = line.substr(equal + 1);
        if (key == "id") newId = (unsigned int) strtoul(value.c_str(), NULL, 10);
        else if (key == "set") setId = value;
        else if (key == "friend") name = value;
        else if (key == "first") begins = atoi(value.c_str());
        else if (key == "seat") sits = atoi(value.c_str());
        else if (key == "pays") wants = value == "1";
        else if (key == "mine") keeps = value == "1";
        else if (key == "given") gave = atoi(value.c_str());
        else if (key == "wins") won = readList(value);
        else if (key == "cards") cards = readList(value);
        else if (key == "moves") played = value;
        else if (key == "deck") made = readList(value);
        else if (key == "lands") basics = readList(value);
        else if (key == "end") whole = true;
    }
    if (!whole || basics.size() != 6 || won.size() != 2 || !begin(newId, setId, cards, begins, sits) || !follow(played)
        || gave < 0 || gave > (int) picks[seat].size() || !isPart(made, picks[seat]))
    {
        *this = Winston();
        return false;
    }
    friendName = name;
    pays = wants;
    mine = keeps;
    given = gave;
    deck = made;
    for (int i = 0; i < 6; ++i)
        lands[i] = std::max(0, std::min(30, basics[i]));
    for (int i = 0; i < 2; ++i)
        wins[i] = std::max(0, std::min((int) WINS, won[i]));
    return true;
}
