#ifndef _TRANSLATE_H_
#define _TRANSLATE_H_

#include <string>
#include <map>
#include <vector>

#if defined _DEBUG
#define DEBUG_TRANSLATE
#endif

using namespace std;

/* The lines "text=translation" of a language, in one piece of memory: a map with two strings for each line took
   five times as much, up to 3 MB of the PSP's memory. The last line about a text counts. */
class Dictionary
{
public:
    void read(const string& contents, bool pagebreaks = false); //adds the lines of a file. With pagebreaks an @ starts a new line
    void add(const string& from, const string& to);
    const char * find(const string& text) const; //NULL if there is none
    void clear();

private:
    string mText; //each text and its translation, both with a 0 at their end
    vector<unsigned int> mStarts; //where each text begins, in alphabetical order

    void sort();
};

class Translator
{
protected:
    static Translator * mInstance;
    bool initDone;

    void load(const string& filename, Dictionary& dictionary);
public:
    Dictionary values;
    Dictionary tempValues;
    Dictionary deckValues;
#if defined DEBUG_TRANSLATE
    map<string,int> missingValues;
    map<string,int> dontCareValues;
    int checkMisses;
#endif
    string translate(string toTranslate);
    Translator();
    ~Translator();
    int Add(string from, string to);
    void initCards();
    void initDecks();
    void init();
    static Translator * GetInstance();
    static void EndInstance();
};

string _(string toTranslate);

extern bool neofont;
#endif
