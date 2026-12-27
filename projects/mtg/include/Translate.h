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
    //Adds the lines of a file. \n stands for a new line, and with pagebreaks an @ too. \xB0 is the character with that number: so
    //a file with Chinese characters can be plain ASCII, which every way of sending it leaves as it is.
    //The fonts for European languages have no letters with accents, and left them out. With umlauts ("ue") or without, they come
    //as plain letters
    enum Letters { AS_THEY_ARE, PLAIN, PLAIN_UMLAUTS };
    void read(const string& contents, Letters letters = AS_THEY_ARE, bool pagebreaks = false);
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

    Dictionary::Letters letters;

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
/// A text with a number in it: "Draw %s". A language may also have a line for one number ("Draw 1")
string _(const char * text, const string& number);
/// A word that means something else here than in other places, or than a card of that name. The line of the language file is
/// "Clear (button)=...", and "Clear=..." where there is none
string translateAs(const string& text, const char * meaning);

extern bool neofont;
#endif
