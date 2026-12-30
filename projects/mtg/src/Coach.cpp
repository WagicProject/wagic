#include "PrecompiledHeader.h"

#include "Coach.h"
#include "ActionLayer.h"
#include "ActionStack.h"
#include "DuelLayers.h"
#include "GameObserver.h"
#include "Learning.h"
#include "MTGCardInstance.h"
#include "Speech.h"
#include "Translate.h"

namespace
{
    const float kHesitates = 9; //seconds without a button
    const float kStays = 7; //seconds a sentence is there
    const int kAlone[] = { Learning::ALONE_LAND, Learning::ALONE_CREATURE, Learning::ALONE_ATTACK, Learning::ALONE_HOME };

    JButton phaseButton()
    {
        return options[Options::REVERSETRIGGERS].number ? JGE_BTN_NEXT : JGE_BTN_PREV;
    }

    string about(const char * text, MTGCardInstance * card)
    {
        char line[256];
        snprintf(line, sizeof(line), _(text).c_str(), _(card->getName()).c_str());
        return line;
    }
}

Coach * Coach::create(GameObserver * game, bool practice)
{
    if (practice)
        return NEW Coach(game, true);
    if (!Learning::leads() || game->isOnline() || game->players.size() < 2 || game->players[0]->isAI() || !game->players[1]->isAI())
        return NULL;
    for (int i = 0; i < KINDS; ++i)
        if (Learning::alone(kAlone[i]) < 2)
            return NEW Coach(game, false);
    return NULL;
}

Coach::Coach(GameObserver * game, bool practice) :
    mGame(game), mPractice(practice), mTime(0), mIdle(0), mLook(0), mTurn(-1), mStopped(false)
{
    for (int i = 0; i < KINDS; ++i)
        mHinted[i] = mDone[i] = mCould[i] = false;
}

bool Coach::isMyMove() const
{
    Player * me = mGame->players[0];
    return !mGame->didWin() && mGame->currentPlayer == me && mGame->currentlyActing() == me && !mGame->getCurrentTargetChooser()
        && !mGame->openingHandPending && !mGame->mLayers->actionLayer()->menuObject && !mGame->mLayers->stackLayer()->getNext(NULL, 0, NOT_RESOLVED);
}

bool Coach::wants(Kind kind) const
{
    return !mHinted[kind] && !mDone[kind] && (mPractice || Learning::alone(kAlone[kind]) < 2);
}

MTGCardInstance * Coach::playable(bool land) const
{
    const vector<MTGCardInstance *>& hand = mGame->players[0]->game->hand->cards;
    for (size_t i = 0; i < hand.size(); ++i)
        if ((land ? hand[i]->isLand() : hand[i]->isCreature()) && mGame->mLayers->actionLayer()->isReactingToClick(hand[i]))
            return hand[i];
    return NULL;
}

string Coach::hint(Kind kind) const
{
    const GamePhase phase = mGame->getCurrentGamePhase();
    const bool main = phase == MTG_PHASE_FIRSTMAIN || phase == MTG_PHASE_SECONDMAIN;
    const vector<MTGCardInstance *>& mine = mGame->players[0]->game->inPlay->cards;
    const vector<MTGCardInstance *>& theirs = mGame->players[1]->game->inPlay->cards;
    if (kind == LAND)
        return main && playable(true) ? _("You can still play a land.") : string("");
    if (kind == CREATURE)
    {
        MTGCardInstance * card = main ? playable(false) : NULL;
        return card ? about("You have enough mana for %s.", card) : string("");
    }
    if (phase != MTG_PHASE_COMBATATTACKERS)
        return "";
    MTGCardInstance * ready = NULL;
    int attackers = 0, atHome = 0, danger = 0;
    for (size_t i = 0; i < theirs.size(); ++i)
        if (theirs[i]->isCreature())
            danger += MAX(0, theirs[i]->getPower());
    for (size_t i = 0; i < mine.size(); ++i)
    {
        MTGCardInstance * card = mine[i];
        if (!card->isCreature())
            continue;
        if (card->isAttacker())
        {
            ++attackers;
            continue;
        }
        if (!card->isTapped())
            ++atHome;
        if (!card->canAttack() || card->getPower() < 1)
            continue;
        //only an attack that is clearly good: nobody blocks it and kills it
        bool safe = true;
        for (size_t j = 0; j < theirs.size(); ++j)
            if (theirs[j]->isCreature() && !theirs[j]->isTapped() && theirs[j]->getPower() >= card->getToughness() && theirs[j]->canBlock(card))
                safe = false;
        if (safe)
            ready = card;
    }
    if (kind == ATTACK)
        return !attackers && ready ? about("%s can attack.", ready) : string("");
    return attackers && !atHome && danger * 3 >= mGame->players[0]->life ? _("If you attack with everything, nobody is left to block.") : string("");
}

bool Coach::speak(Kind kind)
{
    if (!wants(kind))
        return false;
    const string text = hint(kind);
    if (text.empty())
        return false;
    mHinted[kind] = true;
    say(text);
    return true;
}

void Coach::say(const string& text)
{
    mText = text;
    mTime = 0;
}

void Coach::didAlone(Kind kind)
{
    if (mDone[kind])
        return;
    mDone[kind] = true;
    if (!mHinted[kind] && !mPractice)
        Learning::didAlone(kAlone[kind]);
}

void Coach::look()
{
    const GamePhase phase = mGame->getCurrentGamePhase();
    if (phase == MTG_PHASE_FIRSTMAIN || phase == MTG_PHASE_SECONDMAIN)
    {
        //it was possible, and is not any more: the player did it
        const bool land = playable(true) != NULL, creature = playable(false) != NULL;
        if (mCould[LAND] && !land)
            didAlone(LAND);
        if (mCould[CREATURE] && !creature)
            didAlone(CREATURE);
        mCould[LAND] = land;
        mCould[CREATURE] = creature;
    }
    if (phase != MTG_PHASE_COMBATBLOCKERS && phase != MTG_PHASE_COMBATDAMAGE)
        return;
    int attackers = 0, atHome = 0, danger = 0;
    const vector<MTGCardInstance *>& mine = mGame->players[0]->game->inPlay->cards;
    const vector<MTGCardInstance *>& theirs = mGame->players[1]->game->inPlay->cards;
    for (size_t i = 0; i < mine.size(); ++i)
        if (mine[i]->isCreature())
            ++(mine[i]->isAttacker() ? attackers : atHome);
    for (size_t i = 0; i < theirs.size(); ++i)
        danger += theirs[i]->isCreature() ? 1 : 0;
    if (attackers)
        didAlone(ATTACK);
    if (attackers && atHome && danger)
        didAlone(HOME);
}

void Coach::update(float dt)
{
    mTime += dt;
    mIdle += dt;
    if (mText.size() && mTime > kStays)
        mText = "";
    if (mGame->didWin() || mGame->currentPlayer != mGame->players[0])
    {
        mTurn = -1;
        return;
    }
    if (mTurn != mGame->turn)
    {
        mTurn = mGame->turn;
        mStopped = false;
        for (int i = 0; i < KINDS; ++i)
            mHinted[i] = mDone[i] = mCould[i] = false;
    }
    mLook += dt;
    if (mLook < 0.4f) //looking through the hand takes a while
        return;
    mLook = 0;
    if (!isMyMove())
    {
        mIdle = 0;
        return;
    }
    look();
    if (mIdle > kHesitates && !speak(LAND) && !speak(CREATURE))
        speak(ATTACK);
}

bool Coach::takes(JButton key)
{
    mIdle = 0;
    if (key != phaseButton() || mStopped || !isMyMove())
        return false;
    mStopped = speak(LAND) || speak(CREATURE) || speak(ATTACK) || speak(HOME);
    return mStopped;
}

void Coach::render()
{
    if (mText.empty())
        return;
    const float width = 190;
    Speech::say(mText, 106, 150 - Speech::height(mText, width) / 2, width, mTime);
}
