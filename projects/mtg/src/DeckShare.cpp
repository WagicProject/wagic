#include "PrecompiledHeader.h"

#include "DeckShare.h"
#include "GameOptions.h"
#include "AllAbilities.h"
#include "MTGDeck.h"
#include "WDataSrc.h"
#include "Translate.h"

#include <algorithm>

namespace
{
    const char * const kFolder = "decks/";
    const char * const kMissing = " - missing";
    const size_t kMaxFile = 65536;

    struct Wish
    {
        string name, set;
        int count, zone;
    };
    enum { MAIN, SIDE, COMMANDER, SKIP };

    //Only letters and numbers, small, without accents: lists write names in many ways. UTF-8 and latin-1 give the same.
    string plain(const string& text)
    {
        static const char kLatin[] = "aaaaaa?ceeeeiiiidnooooo?ouuuuyts";
        string result;
        for (size_t i = 0; i < text.size(); ++i)
        {
            unsigned int c = (unsigned char) text[i];
            if (c >= 0xC2 && c < 0xE0 && i + 1 < text.size() && ((unsigned char) text[i + 1] & 0xC0) == 0x80)
                c = ((c & 31) << 6) | ((unsigned char) text[++i] & 63);
            else if (c >= 0xE0 && c < 0xF0 && i + 2 < text.size() && ((unsigned char) text[i + 1] & 0xC0) == 0x80)
            {
                i += 2; //dashes and curly quotes
                continue;
            }
            if (c == 0xC6 || c == 0xE6)
                result += "ae";
            else if (c >= 0xC0 && c <= 0xFF)
            {
                const char letter = kLatin[(c - 0xC0) & 31];
                if (letter != '?') result += letter;
            }
            else if (c < 128 && isalnum(c))
                result += (char) tolower(c);
        }
        return result;
    }

    string trimmed(const string& text)
    {
        const size_t from = text.find_first_not_of(" \t\r\n");
        return from == string::npos ? "" : text.substr(from, text.find_last_not_of(" \t\r\n") - from + 1);
    }

    //A line that only says what comes after it: "Sideboard", "Creatures (12)"
    bool isHeading(const string& line, int& zone, bool& sections)
    {
        string word = line;
        const size_t end = word.find_first_of("(:");
        if (end != string::npos) word = word.substr(0, end);
        word = plain(word);
        if (word == "sideboard" || word == "side" || word == "companion") { zone = SIDE; sections = true; return true; }
        if (word == "commander" || word == "commanders") { zone = COMMANDER; sections = true; return true; }
        if (word == "maybeboard" || word == "considering" || word == "tokens" || word == "about") { zone = SKIP; sections = true; return true; }
        if (word == "deck" || word == "mainboard" || word == "maindeck" || word == "main") { zone = MAIN; sections = true; return true; }
        static const char * const kKinds[] = { "creature", "creatures", "land", "lands", "spell", "spells", "instant", "instants", "sorcery", "sorceries",
            "artifact", "artifacts", "enchantment", "enchantments", "planeswalker", "planeswalkers", "battle", "battles", "other" };
        for (size_t i = 0; i < sizeof(kKinds) / sizeof(kKinds[0]); ++i)
            if (word == kKinds[i]) return true;
        return line[line.size() - 1] == ':';
    }

    bool parse(const string& text, vector<Wish>& wishes)
    {
        std::istringstream stream(text);
        string line;
        int zone = MAIN;
        bool sections = false;
        while (std::getline(stream, line) && wishes.size() < 400)
        {
            if (line.compare(0, 3, "\xEF\xBB\xBF") == 0) line = line.substr(3);
            line = trimmed(line);
            if (line.empty() || line[0] == '#' || line.compare(0, 2, "//") == 0)
                continue;
            Wish wish;
            wish.count = 0;
            wish.zone = zone;
            if (line.size() > 3 && (line.compare(0, 3, "SB:") == 0 || line.compare(0, 3, "sb:") == 0))
            {
                wish.zone = SIDE;
                line = trimmed(line.substr(3));
            }
            size_t at = 0;
            while (at < line.size() && isdigit((unsigned char) line[at]) && at < 4)
                wish.count = wish.count * 10 + line[at++] - '0';
            if (at && at < line.size() && (line[at] == 'x' || line[at] == 'X') && at + 1 < line.size() && isspace((unsigned char) line[at + 1]))
                ++at;
            if (!at || at >= line.size() || !isspace((unsigned char) line[at]))
            {
                at = 0; //a name without a number, or one that begins with a number
                wish.count = 1;
                if (isHeading(line, zone, sections)) continue;
            }
            if (wish.zone == SKIP) continue;
            string name = trimmed(line.substr(at));
            //what sites write after the name: (SET) 123, [SET], *F*, #tag, <number>
            const char * const kEnds[] = { " (", " [", " *", " #", " <", "\t", " ^" };
            size_t end = name.size();
            for (size_t i = 0; i < sizeof(kEnds) / sizeof(kEnds[0]); ++i)
                end = std::min(end, name.find(kEnds[i]));
            if (end + 2 < name.size() && (name[end + 1] == '(' || name[end + 1] == '['))
            {
                const size_t close = name.find_first_of(")]", end);
                if (close != string::npos) wish.set = plain(name.substr(end + 2, close - end - 2));
            }
            wish.name = trimmed(name.substr(0, end));
            wish.count = std::max(0, std::min(wish.count, 99));
            if (wish.count && !plain(wish.name).empty()) wishes.push_back(wish);
        }
        return !wishes.empty();
    }

    void add(std::ostringstream& out, WSrcDeck * deck, const char * heading)
    {
        if (!deck) return;
        vector<string> order;
        map<string, int> counts; //the printings of a card are one line
        for (int i = 0; i < deck->Size(true); ++i)
        {
            MTGCard * card = deck->getCard(i, true);
            const int count = card && card->data ? deck->count(card) : 0;
            if (count < 1) continue;
            const string name = card->data->getName();
            if (!counts[name]) order.push_back(name);
            counts[name] += count;
        }
        if (order.empty()) return;
        std::sort(order.begin(), order.end());
        if (out.str().size()) out << "\n";
        out << heading << "\n";
        for (size_t i = 0; i < order.size(); ++i)
            out << counts[order[i]] << " " << order[i] << "\n";
    }

    struct Owned
    {
        int id, left;
        string set;
    };
    typedef map<string, vector<Owned> > Shelf;

    //Takes the copies for a card out of what is left: first those of the set that was asked for, then the printing with most copies
    int take(Shelf& shelf, const Wish& wish, vector<int>& ids)
    {
        Shelf::iterator found = shelf.find(plain(wish.name));
        const size_t slash = wish.name.find('/');
        if (found == shelf.end() && slash != string::npos)
            found = shelf.find(plain(wish.name.substr(0, slash))); //the front of a card with two sides
        if (found == shelf.end()) return 0;
        int got = 0;
        while (got < wish.count)
        {
            Owned * best = NULL;
            for (size_t i = 0; i < found->second.size(); ++i)
            {
                Owned& one = found->second[i];
                if (one.left < 1) continue;
                const bool match = one.set == wish.set, bestMatch = best && best->set == wish.set;
                if (!best || (match && !bestMatch) || (match == bestMatch && one.left > best->left)) best = &one;
            }
            if (!best) break;
            --best->left;
            ids.push_back(best->id);
            ++got;
        }
        return got;
    }

    string number(int n)
    {
        std::ostringstream out;
        out << n;
        return out.str();
    }
}

string DeckShare::folder()
{
    return "User/decks";
}

vector<string> DeckShare::lists()
{
    vector<string> names, files = JFileSystem::GetInstance()->scanfolder(kFolder);
    for (size_t i = 0; i < files.size(); ++i)
    {
        string name = files[i];
        const size_t slash = name.find_last_of('/');
        if (slash != string::npos) name = name.substr(slash + 1);
        if (name.size() < 5 || name[0] == '.') continue;
        string end = name.substr(name.size() - 4);
        std::transform(end.begin(), end.end(), end.begin(), ::tolower);
        if (end != ".txt") continue;
        name = name.substr(0, name.size() - 4);
        if (name.size() > strlen(kMissing) && name.substr(name.size() - strlen(kMissing)) == kMissing) continue;
        names.push_back(name);
    }
    std::sort(names.begin(), names.end());
    return names;
}

bool DeckShare::write(const string& name, WSrcDeck * deck, WSrcDeck * sideboard, WSrcDeck * commander, string& file)
{
    string safe;
    for (size_t i = 0; i < name.size() && safe.size() < 40; ++i)
    {
        const unsigned char c = (unsigned char) name[i];
        safe += isalnum(c) || c == ' ' || c == '-' || c == '_' || c == '\'' ? (char) c : '_';
    }
    safe = trimmed(safe);
    if (safe.empty()) safe = "Deck";
    std::ostringstream text;
    add(text, commander, "Commander");
    add(text, deck, "Deck");
    add(text, sideboard, "Sideboard");
    file = safe + ".txt";
    if (text.str().empty()) return false;
    JFileSystem::GetInstance()->MakeDir(kFolder);
    std::ofstream out;
    if (!JFileSystem::GetInstance()->openForWrite(out, kFolder + file)) return false;
    out << text.str();
    out.close();
    return !out.fail();
}

DeckShare::Result DeckShare::read(const string& list, MTGDeck * collection)
{
    Result result;
    result.name = list;
    JFileSystem * files = JFileSystem::GetInstance();
    string text;
    vector<Wish> wishes;
    if (!collection || !files->readIntoString(kFolder + list + ".txt", text) || text.size() > kMaxFile || !parse(text, wishes))
        return result;

    Shelf shelf;
    for (map<int, int>::const_iterator it = collection->cards.begin(); it != collection->cards.end(); ++it)
    {
        MTGCard * card = it->second > 0 ? collection->getCardById(it->first) : NULL;
        if (!card || !card->data) continue;
        Owned one;
        one.id = it->first;
        one.left = it->second;
        one.set = plain(setlist[card->setId]);
        shelf[plain(card->data->getName())].push_back(one);
    }

    MTGDeck deck(MTGCollection());
    vector<string> missing;
    for (size_t i = 0; i < wishes.size(); ++i)
    {
        vector<int> ids;
        const int got = take(shelf, wishes[i], ids);
        result.wanted += wishes[i].count;
        result.found += got;
        for (size_t j = 0; j < ids.size(); ++j)
            if (wishes[i].zone == SIDE) deck.Sideboard.push_back(number(ids[j]));
            else if (wishes[i].zone == COMMANDER) deck.CommandZone.push_back(number(ids[j]));
            else deck.add(ids[j]);
        if (got < wishes[i].count) missing.push_back(number(wishes[i].count - got) + " " + wishes[i].name);
    }

    const string missingFile = kFolder + list + kMissing + ".txt";
    if (missing.empty())
        files->Remove(missingFile);
    else
    {
        std::ofstream out;
        if (files->openForWrite(out, missingFile))
            for (size_t i = 0; i < missing.size(); ++i)
                out << missing[i] << "\n";
        deck.meta_desc = _("Missing:") + " ";
        for (size_t i = 0; i < missing.size() && i < 6; ++i)
            deck.meta_desc += (i ? ", " : "") + missing[i];
        if (missing.size() > 6) deck.meta_desc += "...";
    }
    if (!result.found) return result;

    int id = 1;
    string file;
    for (;; ++id)
    {
        file = options.profileFile("", "", false) + "/deck" + number(id) + ".txt";
        if (!files->FileExists(file)) break;
    }
    deck.meta_name = list.substr(0, 24);
    deck.save(file, false, deck.meta_name, deck.meta_desc);
    if (files->FileExists(file)) result.deckId = id;
    return result;
}
