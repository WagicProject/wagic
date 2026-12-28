#include "PrecompiledHeader.h"

#include "Translate.h"
#include "utils.h"

namespace
{
    struct Before
    {
        const string& text;
        Before(const string& text) : text(text) {}
        bool operator()(unsigned int a, unsigned int b) const { return strcmp(&text[a], &text[b]) < 0; }
    };

    //Characters 0x80 to 0xFF of Windows-1252, which holds those of Latin-1
    const char * const kPlain[128] = {
        "", "", "'", "f", "\"", "...", "", "", "^", "", "S", "'", "OE", "", "Z", "",
        "", "'", "'", "\"", "\"", "-", "-", "-", "~", "", "s", "'", "oe", "", "z", "Y",
        " ", "", "c", "", "", "", "|", "", "", "", "a", "\"", "", "", "", "",
        "", "", "2", "3", "'", "u", "", "-", "", "1", "o", "\"", "1/4", "1/2", "3/4", "",
        "A", "A", "A", "A", "A", "A", "Ae", "C", "E", "E", "E", "E", "I", "I", "I", "I",
        "D", "N", "O", "O", "O", "O", "O", "x", "O", "U", "U", "U", "U", "Y", "Th", "ss",
        "a", "a", "a", "a", "a", "a", "ae", "c", "e", "e", "e", "e", "i", "i", "i", "i",
        "d", "n", "o", "o", "o", "o", "o", "/", "o", "u", "u", "u", "u", "y", "th", "y" };

    //The character that starts here, as plain letters. Reads UTF-8 and Windows-1252. at goes to its last byte
    string plain(const string& text, size_t& at, size_t end, bool umlauts)
    {
        unsigned int c = (unsigned char) text[at];
        const unsigned int second = at + 1 < end ? (unsigned char) text[at + 1] : 0;
        const unsigned int third = at + 2 < end ? (unsigned char) text[at + 2] : 0;
        if ((c == 0xC2 || c == 0xC3) && (second & 0xC0) == 0x80)
        {
            c = (c - 0xC2) * 64 + second;
            ++at;
        }
        else if (c == 0xC5 && (second == 0x92 || second == 0x93)) //OE, oe
        {
            ++at;
            return second == 0x92 ? "OE" : "oe";
        }
        else if (c == 0xE2 && second == 0x80 && (third & 0xC0) == 0x80) //dashes, quotation marks and dots
        {
            at += 2;
            return third <= 0x95 ? "-" : third <= 0x9B ? "'" : third <= 0x9F ? "\"" : third == 0xA6 ? "..." : "";
        }
        if (umlauts)
            switch (c)
            {
            case 0xC4: return "Ae";
            case 0xD6: return "Oe";
            case 0xDC: return "Ue";
            case 0xE4: return "ae";
            case 0xF6: return "oe";
            case 0xFC: return "ue";
            }
        return kPlain[c - 128];
    }

    int hex(char c)
    {
        return c >= '0' && c <= '9' ? c - '0' : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1;
    }
}

//The text of a file. Where letters stay as they are nothing gets longer, and it is changed where it lies: the cards in Chinese
//are 1.1 MB, and there is no room for them twice
void Dictionary::read(string& contents, Letters letters, bool pagebreaks)
{
    const bool inPlace = mText.empty() && letters == AS_THEY_ARE;
    if (inPlace)
    {
        if (contents.empty() || contents[contents.size() - 1] != '\n') contents += '\n';
        mText.swap(contents);
    }
    else
        mText.reserve(mText.size() + contents.size() + 1);
    const string& from = inPlace ? mText : contents;
    const size_t size = from.size();
    size_t at = inPlace ? 0 : mText.size(); //where the next letter goes
#define PUT(c) do { if (inPlace) mText[at] = (c); else mText += (c); ++at; } while (0)
    for (size_t start = from.compare(0, 3, "\xEF\xBB\xBF") == 0 ? 3 : 0; start < size;) //some start with a mark
    {
        size_t end = from.find('\n', start);
        if (end == string::npos) end = size;
        const size_t next = end + 1;
        if (end > start && from[end - 1] == '\r') --end; //Handle DOS files
        const size_t middle = from.find('=', start);
        if (middle != string::npos && middle + 1 < end) //(where the translation is empty, the English text is shown)
        {
            mStarts.push_back(at);
            for (size_t i = start; i < end; ++i)
            {
                const char c = from[i];
                if (i == middle)
                    PUT('\0');
                else if (c == '\\' && i + 1 < end && from[i + 1] == 'n')
                {
                    PUT('\n');
                    ++i;
                }
                else if (c == '\\' && i + 3 < end && from[i + 1] == 'x' && hex(from[i + 2]) >= 0 && hex(from[i + 3]) >= 0)
                {
                    PUT((char) (hex(from[i + 2]) * 16 + hex(from[i + 3])));
                    i += 3;
                }
                else if (pagebreaks && c == '@')
                    PUT('\n');
                else if ((c & 0x80) && i > middle && letters != AS_THEY_ARE)
                {
                    mText += plain(from, i, end, letters == PLAIN_UMLAUTS);
                    at = mText.size();
                }
                else
                    PUT(c);
            }
            PUT('\0');
        }
        start = next;
    }
#undef PUT
    if (inPlace) mText.resize(at);
    sort();
}

void Dictionary::add(const string& from, const string& to)
{
    mStarts.push_back(mText.size());
    mText += from + '\0' + to + '\0';
    sort();
}

void Dictionary::sort()
{
    std::stable_sort(mStarts.begin(), mStarts.end(), Before(mText));
}

const char * Dictionary::find(const string& text) const
{
    size_t low = 0, high = mStarts.size(); //the first one after it
    while (low < high)
    {
        const size_t middle = (low + high) / 2;
        if (strcmp(&mText[mStarts[middle]], text.c_str()) <= 0) low = middle + 1;
        else high = middle;
    }
    if (!low || text != &mText[mStarts[low - 1]]) return NULL;
    return &mText[mStarts[low - 1]] + text.size() + 1;
}

void Dictionary::clear()
{
    string().swap(mText); //gives the memory back, too
    vector<unsigned int>().swap(mStarts);
}

Translator * Translator::mInstance = NULL;

Translator * Translator::GetInstance()
{
    if (!mInstance) mInstance = NEW Translator();
    return mInstance;
}

void Translator::EndInstance()
{
    SAFE_DELETE(mInstance);
}

int Translator::Add(string from, string to)
{
    values.add(from, to);
    return 1;
}

string Translator::translate(string value)
{
    //if (!initDone) init();
    if (const char * found = values.find(value)) return found;
#if defined DEBUG_TRANSLATE
    if (checkMisses)
    {
        map<string,int>::iterator it2 = dontCareValues.find(value);
        if (it2 == dontCareValues.end())
        missingValues[value] = 1;
    }
#endif
    return value;
}

Translator::~Translator()
{
#if defined DEBUG_TRANSLATE
    if (!checkMisses) return;
    std::ofstream file;
    if (JFileSystem::GetInstance()->openForWrite(file, "lang/missing.txt"))
    {
        char writer[4096];
        map<string,int>::iterator it;
        for (it = missingValues.begin(); it!=missingValues.end(); it++)
        {
            sprintf(writer,"%s=\n", it->first.c_str());
            file<<writer;
        }
        file.close();
    }
#endif
}
Translator::Translator()
{
    initDone = false;
    neofont = false;
    letters = Dictionary::AS_THEY_ARE;
    //init();
}

void Translator::load(const string& filename, Dictionary& dictionary)
{

    std::string contents;
    if (JFileSystem::GetInstance()->readIntoString(filename, contents))
    {
        initDone = true;
#if defined DEBUG_TRANSLATE
        checkMisses = 1;
#endif
        dictionary.read(contents, letters);
    }

#if defined DEBUG_TRANSLATE
    if (!checkMisses) return;

    if (JFileSystem::GetInstance()->readIntoString("lang/dontcare.txt", contents))
    {
        std::stringstream stream(contents);
        string s;
        while(std::getline(stream,s))
        {
            if (!s.size()) continue;
            if (s[s.size()-1] == '\r') s.erase(s.size()-1); //Handle DOS files
            size_t found = s.find('=');
            if (found != string::npos)
            s = s.substr(0,found);
            dontCareValues[s] = 1;
        }
    }
#endif
}

void Translator::initCards()
{
    string lang = options[Options::LANG].str;
    if (!lang.size()) return;
    string cards_dict = "lang/" + lang + "_cards.txt";
    load(cards_dict, tempValues);
}

void Translator::initDecks()
{
    string lang = options[Options::LANG].str;
    if (!lang.size()) return;
    string decks_dict = "lang/" + lang + "_decks.txt";

    // Load file
    std::string contents;
    if (JFileSystem::GetInstance()->readIntoString(decks_dict, contents))
    {
        initDone = true;
        // Note: general language files don't include any line-break infomation
        deckValues.read(contents, letters, true);
    }
}

void Translator::init()
{
#if defined DEBUG_TRANSLATE
    checkMisses = 0;
#endif
    string lang = options[Options::LANG].str;
    if (!lang.size()) return;
    string name = "lang/" + lang + ".txt";

    if (fileExists(name.c_str()))
    {
        // fixup for multibyte support.
        std::transform(lang.begin(), lang.end(), lang.begin(), ::tolower);
        if (lang.compare("cn") == 0 || lang.compare("jp") == 0)
            neofont = true;
        else
            neofont = false;
        letters = neofont ? Dictionary::AS_THEY_ARE : lang == "de" ? Dictionary::PLAIN_UMLAUTS : Dictionary::PLAIN;
        initDone = true;
        load(name, values);
        load("lang/" + lang + "_more.txt", values); //for a language whose file is not UTF-8 or ASCII
    }

    initCards();
    initDecks();
}

string _(string toTranslate)
{
    Translator * t = Translator::GetInstance();
    return t->translate(toTranslate);
}

string _(const char * text, const string& number)
{
    string format = text;
    const string whole = string(format).replace(format.find("%s"), 2, number);
    const string line = _(whole);
    if (line != whole) return line;
    format = _(format);
    const size_t at = format.find("%s");
    return at == string::npos ? whole : format.replace(at, 2, number);
}

string translateAs(const string& text, const char * meaning)
{
    const string key = text + " (" + meaning + ")", line = _(key);
    return line == key ? _(text) : line;
}

bool neofont;
