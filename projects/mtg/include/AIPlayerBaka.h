#ifndef _AI_PLAYER_BAKA_H_
#define _AI_PLAYER_BAKA_H_

#include "AIPlayer.h"
#include "AllAbilities.h"
#include "AIParams.h"

class AIStats;
class AIHints;
class AIHint;
class Spell;


//Would love to define those classes as private nested classes inside of AIPlayerBaka, but they are used by AIHints (which itself should be known only by AIPlayerBaka anyways)
// Any way to clean this up and make all the AIPlayerBaka universe (AIHints, AIPlayerBaka, OrderedAIAction) "closed" ?
class OrderedAIAction: public AIAction
{
protected:
    Player * getPlayerTarget();

public:
    int efficiency;
    
    OrderedAIAction(AIPlayer * owner, MTGAbility * a, MTGCardInstance * c, MTGCardInstance * t = NULL)
        : AIAction(owner, a, c, t), efficiency(-1)
    {
    };

    OrderedAIAction(AIPlayer * owner, MTGCardInstance * c, MTGCardInstance * t = NULL);

    OrderedAIAction(AIPlayer * owner, Player * p)//player targeting through spells
        : AIAction(owner,p), efficiency(-1)
    {
    };

    OrderedAIAction(AIPlayer * owner, MTGAbility * a, MTGCardInstance * c, vector<Targetable*>targetCards)
        : AIAction(owner,a,  c, targetCards), efficiency(-1)
    {
    };

    OrderedAIAction(AIPlayer * owner, MTGAbility * a, Player * p, MTGCardInstance * c)//player targeting through abilities.
        : AIAction(owner, a, p, c), efficiency(-1)
    {
    };
    int getEfficiency();

    // Functions depending on the type of Ability
    int getEfficiency(AADamager * aad);

    int getRevealedEfficiency(MTGAbility * ability);

};

// compares Abilities efficiency
class CmpAbilities
{ 
public:
    bool operator()(const OrderedAIAction& a1, const OrderedAIAction& a2) const
    {
        OrderedAIAction* a1Ptr = const_cast<OrderedAIAction*>(&a1);
        OrderedAIAction* a2Ptr = const_cast<OrderedAIAction*>(&a2);
        int e1 = a1Ptr->getEfficiency();
        int e2 = a2Ptr->getEfficiency();
        if (e1 == e2) return a1Ptr->id < a2Ptr->id;
        return (e1 > e2);
    }
};

typedef std::map<OrderedAIAction, int, CmpAbilities> RankingContainer;


class AIPlayerBaka: public AIPlayer{
 protected:
    virtual int orderBlockers();
    virtual int combatDamages();
    virtual int interruptIfICan();
    virtual int chooseAttackers();
    virtual int chooseBlockers();
    int chooseAttackersByFight();
    int chooseBlockersByFight();
    void keepBestTarget(TargetChooser * tc, vector<Targetable*>& targets, bool mine);
    int finishTargets(TargetChooser * tc);
    void keepWithinTotal(TargetChooser * tc, vector<Targetable*>& targets);
    void keepDifferentNames(vector<Targetable*>& targets);
    enum { kMostActsInAStep = 60 };
    virtual int mostActs() const { return kMostActsInAStep; }
    int mActsTurn, mActsPhase, mActs; //how many things were done in this step of this turn
    virtual int canFirstStrikeKill(MTGCardInstance * card, MTGCardInstance *ennemy);
    virtual int effectBadOrGood(MTGCardInstance * card, int mode = MODE_PUTINTOPLAY, TargetChooser * tc = NULL);
    virtual bool shouldAIForceAttack(MTGCardInstance* card, bool globalAttack);

    // returns 1 if the AI algorithm supports a given cost (ex:simple mana cost), 0 otherwise (ex: cost involves Sacrificing a target)
    virtual int CanHandleCost(ManaCost * cost, MTGCardInstance * card = NULL); 

    //Tries to play an ability recommended by the deck creator
    virtual int selectHintAbility();

    virtual vector<MTGAbility*> canPayMana(MTGCardInstance * card, ManaCost * mCost, int anytypeofmana);
    virtual vector<MTGAbility*> canPayMana(MTGCardInstance * card, ManaCost * mCost, int anytypeofmana, map<MTGCardInstance*, bool> &usedCards, bool searchingAgain = false);
    //the lands (and other sources of mana) to tap for a cost; empty: it cannot be paid, or is paid from the mana pool (AIChoices.cpp)
    vector<MTGAbility*> findPayment(MTGCardInstance * card, ManaCost * cost, int anytypeofmana);
    virtual vector<MTGAbility*> canPaySunBurst(ManaCost * mCost = NULL);

    virtual MTGCardInstance * chooseCard(TargetChooser * tc, MTGCardInstance * source, int random = 0);
    virtual int selectMenuOption();

    virtual AIStats * getStats();

    int payAlternative;
    MTGCardInstance * nextCardToPlay;
    MTGCardInstance * activateCombo();
    TargetChooser * GetComboTc(GameObserver * observer, TargetChooser * tc = NULL);
    AIHints * hints;
    AIStats * stats;
    int oldGamePhase;
    float timer;
    virtual MTGCardInstance * FindCardToPlay(ManaCost * potentialMana, const char * type);
    vector<MTGCardInstance*>comboCards;

    //What to do beyond "the most expensive card I can pay" (AIChoices.cpp)
    enum { ROLE_NONE, ROLE_COUNTER, ROLE_FOG, ROLE_WIPE, ROLE_REMOVAL, ROLE_TRICK, ROLE_DRAW };
    int roleOf(MTGCardInstance * card);
    bool answer(); //somebody did something, or a step of a turn ends: do I play a card from my hand? false: no
    MTGCardInstance * planMain(ManaCost * mana); //a card that comes before all others in my main phase
    MTGCardInstance * chooseLand(ManaCost * mana);
    MTGCardInstance * tryCard(ManaCost * mana, MTGCardInstance * card); //the card if it can be played now (gotPayments: how), else NULL
    bool castCard(MTGCardInstance * card); //pays for it and clicks it
    bool notNow(MTGCardInstance * card); //the search for a card passes over this one
    float wipeGain(MTGCardInstance * card, int x); //creatures they lose minus creatures I lose
    int incomingDamage();
    MTGCardInstance * mOnly; //the search looks at this card alone, and is sure about it
    int mFogTurn; //the turn in which I last played a fog: one is enough
    bool mIgnoreHints; //the card has a better reason to be played than the hints of the deck
    float landWorth(MTGCardInstance * land, bool useNow); //what this land adds to the ones I have
    const vector<vector<string> > * planOf(MTGCardInstance * card, size_t& piece); //the plan this card is a piece of
    bool pieceComesFirst(MTGCardInstance * card);
    MTGCardInstance * startCombo(ManaCost * mana); //the first card of the combo in comboHint, if it can be paid
    bool mSearching; //tryCard is at work

    //used by MomirPlayer, hence protected instead of private
    virtual int getEfficiency(OrderedAIAction * action);
    virtual int getEfficiency(MTGAbility * ability);
    virtual bool payTheManaCost(ManaCost * cost, int anytypeofmana, MTGCardInstance * card = NULL,vector<MTGAbility*> gotPayment = vector<MTGAbility*>());
    virtual int getCreaturesInfo(Player * player, int neededInfo = INFO_NBCREATURES , int untapMode = 0, int canAttack = 0);
    virtual ManaCost * getPotentialMana(MTGCardInstance * card = NULL);
    vector<MTGAbility*> exactPayment(MTGAbility * a, MTGCardInstance * card, ManaCost * totalPotentialMana);
    void rankAbility(MTGAbility * a, MTGCardInstance * card, ManaCost * totalPotentialMana, RankingContainer& ranking);
    virtual int selectAbility();
    virtual int doAbility(MTGAbility * Specific = NULL, MTGCardInstance * withCard = NULL);

 public:
    enum {
        INFO_NBCREATURES,
        INFO_CREATURESPOWER,
        INFO_CREATURESRANK,
        INFO_CREATURESTOUGHNESS,
        INFO_CREATURESATTACKINGPOWER
    };

    enum {
        NONE,
        OTHER,
        MORPH
    }; // Possbile alternative costs to be used for AI.

    vector<MTGAbility*>gotPayments;
    AIParams params; //what this player may do and how it weighs things

    AIPlayerBaka(GameObserver *observer, string deckFile, string deckfileSmall, string avatarFile, MTGDeck * deck = NULL);
    AIHint * comboHint;
    virtual int Act(float dt);
    void initTimer();
    virtual int computeActions();
    virtual void Render();
    virtual int receiveEvent(WEvent * event);
    virtual ~AIPlayerBaka();
    virtual int affectCombatDamages(CombatStep step);
    virtual int canHandleCost(MTGAbility * ability);
    virtual int chooseTarget(TargetChooser * tc = NULL, Player * forceTarget = NULL,MTGCardInstance * Chosencard = NULL,bool checkonly = false);
    virtual vector<MTGAbility*> canPayManaCost(MTGCardInstance * card = NULL, ManaCost * mCost = NULL, int anytypeofmana = 0){ return canPayMana(card, mCost, anytypeofmana);};

    //used by AIHInts, therefore public instead of private :/
    virtual int createAbilityTargets(MTGAbility * a, MTGCardInstance * c, RankingContainer& ranking);
};

#endif
