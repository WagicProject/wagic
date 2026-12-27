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
}

void Dictionary::read(const string& contents, bool pagebreaks)
{
    mText.reserve(mText.size() + contents.size() + 1);
    for (size_t start = 0; start < contents.size();)
    {
        size_t end = contents.find('\n', start);
        if (end == string::npos) end = contents.size();
        const size_t next = end + 1;
        if (end > start && contents[end - 1] == '\r') --end; //Handle DOS files
        const size_t middle = contents.find('=', start);
        if (middle < end)
        {
            mStarts.push_back(mText.size());
            for (size_t i = start; i < end; ++i)
                mText += i == middle ? '\0' : pagebreaks && contents[i] == '@' ? '\n' : contents[i];
            mText += '\0';
        }
        start = next;
    }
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
        dictionary.read(contents);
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
        deckValues.read(contents, true);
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
        initDone = true;
        load(name, values);
    }

    initCards();
    initDecks();
}

string _(string toTranslate)
{
    Translator * t = Translator::GetInstance();
    return t->translate(toTranslate);
}

bool neofont;
