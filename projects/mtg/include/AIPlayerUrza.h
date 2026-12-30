#ifndef _AI_PLAYER_URZA_H_
#define _AI_PLAYER_URZA_H_

#include "AIPlayerBaka.h"

/**
 Urza, the final boss: the only opponent who knows what his deck is for.

 Tolarian Academy gives a blue mana for every artifact. Mind Over Matter untaps it for every card in the hand, and
 Stroke of Genius turns the mana into cards; when there is mana for more cards than the opponent has left, the opponent
 draws them. Without Mind Over Matter he goes from seven new cards to the next seven until he finds it.
 One thing is done at a time, so that the player can follow it.
 */
class AIPlayerUrza: public AIPlayerBaka
{
public:
    //Has this player anything to answer a spell with? If not, the duel does not stop to ask
    static bool hasAnswer(Player * player);
    enum { kDeck = 1998 }; //ai/baka/deck1998.txt: far behind the others, so that nothing that counts decks meets it

    AIPlayerUrza(GameObserver *observer, string deckFile, string deckfileSmall, string avatarFile, MTGDeck * deck = NULL);
    virtual int computeActions();
    virtual MTGCardInstance * chooseForBottom();

protected:
    //Something that gives mana now
    struct Source
    {
        MTGCardInstance * card;
        MTGAbility * ability;
        int amount, blue;
        int order; //which to use first: what gives no blue, blue, the Academy, what is lost by using it
    };

    virtual int mostActs() const { return 500; }
    void findSources();
    bool answer(); //a question of the game about one of his cards
    bool worthKeeping() const; //the opening hand does something on the first turn
    void act(); //one step of his turn
    bool playLand();
    bool playArtifact(int most); //one that costs no more than this
    bool drawOrWin(MTGCardInstance * spell);
    bool overMatter(); //the turn once Mind Over Matter is on the table
    bool untapAcademy();
    bool cast(MTGCardInstance * card, int mana, int blue, int x = -1); //makes mana first if there is not enough yet
    bool canCast(MTGCardInstance * card);
    bool canMake(int mana, int blue) const;
    MTGCardInstance * inHand(const char * name) const;
    MTGCardInstance * onTable(const char * name) const;
    MTGCardInstance * drawSpell(int& price) const; //one with X, and what it costs without X
    MTGCardInstance * leastNeeded(MTGCardInstance * keep) const;

    vector<Source> mSources;
    int mPool, mPoolBlue; //in the pool
    int mMana, mBlue; //with what can still be made
    int mArtifacts;
    Player * mWhoDraws;
};

#endif
