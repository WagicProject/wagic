#ifndef _AI_PARAMS_H_
#define _AI_PARAMS_H_

#include <string>

//What the computer player may do, and the numbers it weighs things with.
//The game uses the values of AIParams().
struct AIParams
{
    enum
    {
        COMBAT, //1: attackers and blockers come from a calculation of the fight (0: the old rules of thumb; 2: attackers only; 3: blockers only)
        LIFE, //what life is worth next to creatures: more of it and the player trades creatures to keep life
        RISK, //how much the opponent's next attack counts when choosing attackers
        VALUE_BASE, //a creature is worth this...
        VALUE_POWER, //...plus this for each point of power
        VALUE_TOUGHNESS,
        VALUE_KEYWORD, //for each of flying, first strike, deathtouch...
        VALUE_COST, //for each mana it costs
        BUDGET, //how many ways to block are tried one by one before a quicker search takes over
        ATTACKERS_ALL, //up to this many possible attackers, every choice of them is tried
        TARGET, //1: a spell goes to the target where it does most (0: to any target it may have, by chance)
        SURE, //1: a card that is good to play is played (0: nine times out of ten, or six out of ten if the player is not sure about it)
        MOST, //one choice of attackers or blockers works out at most this many fights, then takes the best it has (PSP: about 5 millionths of a second each)
        PAY, //1: finds the lands that pay for a card whatever their colours (0: takes the first ones, and often thinks it cannot pay)
        ANSWER, //1: on the opponent's turn, answers spells and plays instants from the hand (0: hardly ever finds the card)
        FOG, //1: a fog waits for an attack that kills or really hurts
        WIPE, //1: a board wipe is played when the opponent loses this much more than I do (0: nearly never)
        HOLD, //1: instants that draw cards wait for the end of the opponent's turn
        LAND, //1: chooses which land to play (0: the first one)
        COMBO, //1: the "combo" hints of a deck do what they say (0: some forget the mana, lose the card chosen before, pay twice)
        PLAN, //1: the "plan" hints of a deck: plan(a|b;c) = c, a spell, is played as soon as a or b is on the table; permanents of the plan come first
        NB_VALUES
    };

    float v[NB_VALUES];

    AIParams(); //the values the game plays with
    static AIParams old(); //the computer player as it was before any of this
    bool on(int which) const { return v[which] > 0.5f; }
    void read(const std::string& text); //"old", or "combat=1,life=2.5": names as in kNames, anything not named keeps its value
    std::string write() const;
};

#endif
