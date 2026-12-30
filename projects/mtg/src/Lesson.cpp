#include "PrecompiledHeader.h"

#include "Lesson.h"
#include "GameObserver.h"
#include "CardGui.h"
#include "CardSelector.h"
#include "GuiAvatars.h"
#include "MenuSound.h"
#include "Speech.h"
#include "Translate.h"
#include "TranslateKeys.h"

namespace
{
    enum { GLOW_NOTHING, GLOW_ENEMY, GLOW_ME, GLOW_CARD };
    enum
    {
        UNTIL_READ,
        UNTIL_POINTED, //the cursor is on the card
        UNTIL_HAND_OPEN,
        UNTIL_IN_PLAY,
        UNTIL_AIMING, //the spell asks for its target
        UNTIL_GONE, //the card left the enemy's side: {ok} on it does that
        UNTIL_BEATEN, //the same, and the fight does it
        UNTIL_CLOSE, //the card is shown as text
        UNTIL_FAR, //and as a picture again
        UNTIL_ATTACK_STEP,
        UNTIL_ATTACKING,
        UNTIL_ENEMY_TURN,
        UNTIL_ENEMY_ATTACKS,
        UNTIL_BLOCKED, //the card is an attacker, and somebody stands in its way
        UNTIL_MY_TURN,
        UNTIL_WON,
        UNTIL_LAST_READ,
        UNTIL_END
    };

    using Speech::kFadeIn;
    const float kNudge = 0.5f; //seconds a sentence shakes after a wrong button

    JButton phaseButton()
    {
        return options[Options::REVERSETRIGGERS].number ? JGE_BTN_NEXT : JGE_BTN_PREV;
    }

    //What can be taken back: the sentence comes again then. The rest is behind the player for good
    bool canBeUndone(int until)
    {
        return until == UNTIL_POINTED || until == UNTIL_HAND_OPEN || until == UNTIL_AIMING || until == UNTIL_ATTACKING || until == UNTIL_BLOCKED;
    }

    //{ok} on this card does it
    bool isAboutCard(int until)
    {
        return until == UNTIL_POINTED || until == UNTIL_IN_PLAY || until == UNTIL_AIMING || until == UNTIL_GONE || until == UNTIL_ATTACKING || until == UNTIL_BLOCKED;
    }

    //The next phase helps with these. With the others the turn would be over, and nothing learned
    bool needsPhases(int until)
    {
        return until == UNTIL_ATTACK_STEP || until == UNTIL_ENEMY_TURN || until == UNTIL_ENEMY_ATTACKS || until == UNTIL_MY_TURN || until == UNTIL_BEATEN || until == UNTIL_WON;
    }

    const char * const kBear = "Grizzly Bears";
    const char * const kGiant = "Hill Giant";
    const char * const kGoblin = "Goblin Raider";
    const char * const kArmodon = "Trained Armodon";
    const char * const kSpider = "Giant Spider";
    const char * const kDrake = "Wind Drake";
    const char * const kHammer = "Volcanic Hammer";

    const Lesson::Step kLost = { "Not this time. Let's try that again!", GLOW_NOTHING, UNTIL_READ, NULL };

    const Lesson::Step kAttack[] = {
        { "Your enemy has 2 life left. At 0, they lose.", GLOW_ENEMY, UNTIL_READ, NULL },
        { "This is your bear. It hits for 2.", GLOW_CARD, UNTIL_READ, kBear },
        { "Go to your bear with {up} {down} {left} {right}.", GLOW_CARD, UNTIL_POINTED, kBear },
        { "Press {ok} to attack with it.", GLOW_CARD, UNTIL_ATTACKING, kBear },
        { "It attacks! Press {phase} and it hits.", GLOW_NOTHING, UNTIL_WON, NULL },
        { "You win! They have no life left.", GLOW_ENEMY, UNTIL_LAST_READ, NULL },
        { NULL, GLOW_NOTHING, UNTIL_END, NULL }
    };

    const Lesson::Step kMana[] = {
        { "Cards cost mana. Each land makes one mana every turn.", GLOW_CARD, UNTIL_READ, "Mountain" },
        { "Press {hand} to open your hand.", GLOW_NOTHING, UNTIL_HAND_OPEN, "Forest" },
        { "Play the Forest with {ok}. You may play one land each turn.", GLOW_CARD, UNTIL_IN_PLAY, "Forest" },
        { "Two lands, two mana: enough for a bear. Play it with {ok}!", GLOW_CARD, UNTIL_IN_PLAY, kBear },
        { "A new creature has to wait: it can attack in your next turn.", GLOW_CARD, UNTIL_READ, kBear },
        { "Press {phase} until your turn is over.", GLOW_NOTHING, UNTIL_ENEMY_TURN, NULL },
        { "Now it is your enemy's turn ...", GLOW_NOTHING, UNTIL_MY_TURN, NULL },
        { "Your turn, and you drew a card. Press {phase} until you can attack.", GLOW_NOTHING, UNTIL_ATTACK_STEP, kBear },
        { "Now your bear is ready. Attack with {ok}!", GLOW_CARD, UNTIL_ATTACKING, kBear },
        { "Press {phase} and it hits.", GLOW_NOTHING, UNTIL_WON, NULL },
        { "You win! More lands, more mana, bigger creatures.", GLOW_NOTHING, UNTIL_LAST_READ, NULL },
        { NULL, GLOW_NOTHING, UNTIL_END, NULL }
    };

    const Lesson::Step kBlock[] = {
        { "You have 2 life left. Careful!", GLOW_ME, UNTIL_READ, NULL },
        { "This goblin will attack you. It hits for 2.", GLOW_CARD, UNTIL_READ, kGoblin },
        { "Press {phase} until your turn is over.", GLOW_NOTHING, UNTIL_ENEMY_TURN, NULL },
        { "Now it is your enemy's turn ...", GLOW_NOTHING, UNTIL_ENEMY_ATTACKS, kGoblin },
        { "The goblin attacks! Stop it: go to your beast and press {ok}.", GLOW_CARD, UNTIL_AIMING, kArmodon },
        { "Whom does it block? Go to the goblin and press {ok}.", GLOW_CARD, UNTIL_BLOCKED, kGoblin },
        { "Your beast blocks. Press {phase} and they fight.", GLOW_NOTHING, UNTIL_BEATEN, kGoblin },
        { "3 damage was too much for the goblin. Your beast can take 3, and got 2.", GLOW_CARD, UNTIL_READ, kArmodon },
        { "Press {phase} until you can attack.", GLOW_NOTHING, UNTIL_ATTACK_STEP, kArmodon },
        { "Nobody is left to stop you. Attack with {ok}!", GLOW_CARD, UNTIL_ATTACKING, kArmodon },
        { "Press {phase} and it hits.", GLOW_NOTHING, UNTIL_WON, NULL },
        { "You win! A good block can turn a duel.", GLOW_NOTHING, UNTIL_LAST_READ, NULL },
        { NULL, GLOW_NOTHING, UNTIL_END, NULL }
    };

    const Lesson::Step kSpell[] = {
        { "This giant is bigger than your bear. It would block, and win.", GLOW_CARD, UNTIL_READ, kGiant },
        { "But you hold a spell. Open your hand with {hand}.", GLOW_NOTHING, UNTIL_HAND_OPEN, kHammer },
        { "Volcanic Hammer deals 3 damage. Press {ok} to cast it.", GLOW_CARD, UNTIL_AIMING, kHammer },
        { "Now choose who gets hit. Go to the giant and press {ok}.", GLOW_CARD, UNTIL_GONE, kGiant },
        { "The way is free! Press {phase} until you can attack.", GLOW_NOTHING, UNTIL_ATTACK_STEP, kBear },
        { "Attack with {ok}.", GLOW_CARD, UNTIL_ATTACKING, kBear },
        { "Press {phase} and it hits.", GLOW_NOTHING, UNTIL_WON, NULL },
        { "You win! Many spells ask for a target. You choose it.", GLOW_NOTHING, UNTIL_LAST_READ, NULL },
        { NULL, GLOW_NOTHING, UNTIL_END, NULL }
    };

    const Lesson::Step kFlying[] = {
        { "This drake flies. Your bear cannot reach it to block it.", GLOW_CARD, UNTIL_READ, kDrake },
        { "Can your spider? Go to it.", GLOW_CARD, UNTIL_POINTED, kSpider },
        { "Press {view} to read a card.", GLOW_NOTHING, UNTIL_CLOSE, kSpider },
        { "Reach: it can block creatures that fly. Press {view} until you see the picture.", GLOW_NOTHING, UNTIL_FAR, kSpider },
        { "Press {phase} until your turn is over.", GLOW_NOTHING, UNTIL_ENEMY_TURN, NULL },
        { "Now it is your enemy's turn ...", GLOW_NOTHING, UNTIL_ENEMY_ATTACKS, kDrake },
        { "The drake attacks! Block with your spider: {ok}.", GLOW_CARD, UNTIL_AIMING, kSpider },
        { "Now go to the drake and press {ok}.", GLOW_CARD, UNTIL_BLOCKED, kDrake },
        { "Press {phase} and they fight.", GLOW_NOTHING, UNTIL_BEATEN, kDrake },
        { "The spider caught it! Press {phase} until you can attack.", GLOW_NOTHING, UNTIL_ATTACK_STEP, kBear },
        { "Attack with your bear.", GLOW_CARD, UNTIL_ATTACKING, kBear },
        { "Press {phase} and it hits.", GLOW_NOTHING, UNTIL_WON, NULL },
        { "You win! When a card is new to you, read it.", GLOW_NOTHING, UNTIL_LAST_READ, NULL },
        { NULL, GLOW_NOTHING, UNTIL_END, NULL }
    };

    const Lesson::Step kDuel[] = {
        { "Now a whole duel. You both start with 10 life.", GLOW_ENEMY, UNTIL_READ, NULL },
        { "Each turn: draw a card, play a land, play a creature, attack.", GLOW_NOTHING, UNTIL_READ, NULL },
        { "", GLOW_NOTHING, UNTIL_WON, NULL },
        { "You win! Now you know how to play Magic.", GLOW_NOTHING, UNTIL_LAST_READ, NULL },
        { NULL, GLOW_NOTHING, UNTIL_END, NULL }
    };
}

Lesson * Lesson::create(const string& id, GameObserver * game, bool again)
{
    static const struct { const char * id; const Step * steps; } all[] = {
        { "attack", kAttack }, { "mana", kMana }, { "block", kBlock }, { "spell", kSpell }, { "flying", kFlying }, { "duel", kDuel }
    };
    for (size_t i = 0; i < sizeof(all) / sizeof(*all); ++i)
        if (id == all[i].id)
            return NEW Lesson(all[i].steps, game, again);
    return NULL;
}

Lesson::Lesson(const Step * steps, GameObserver * game, bool again) :
    mSteps(steps), mGame(game), mAt(0), mFrom(0), mTime(0), mWrong(0), mOver(false), mAgain(again), mPlaced(-1), mShown(false)
{
}

const Lesson::Step& Lesson::now() const
{
    return mAgain ? kLost : mSteps[mAt];
}

//On the table first, then in the hand
MTGCardInstance * Lesson::find(const char * name) const
{
    if (!name)
        return NULL;
    MTGGameZone * zones[] = { mGame->players[0]->game->inPlay, mGame->players[1]->game->inPlay, mGame->players[0]->game->hand };
    for (int z = 0; z < 3; ++z)
        for (size_t i = 0; i < zones[z]->cards.size(); ++i)
            if (zones[z]->cards[i]->name == name)
                return zones[z]->cards[i];
    return NULL;
}

bool Lesson::pointsAt(MTGCardInstance * card) const
{
    return card && card->view && static_cast<Pos *>(mGame->getCardSelector()->chosen()) == card->view.get();
}

//Next to the card, unless the cursor is on the table already: from the hand or from a player it is a long way, and easy to miss
void Lesson::placeCursor(MTGCardInstance * card) const
{
    if (!card || !card->view || card->currentZone == mGame->players[0]->game->hand)
        return;
    const Pos * at = card->view, * from = static_cast<Pos *>(mGame->getCardSelector()->chosen());
    PlayGuiObject * best = NULL;
    float nearest = 0;
    for (int p = 0; p < 2; ++p)
    {
        const vector<MTGCardInstance *>& cards = mGame->players[p]->game->inPlay->cards;
        for (size_t i = 0; i < cards.size(); ++i)
        {
            PlayGuiObject * other = dynamic_cast<PlayGuiObject *>(cards[i]->view.get());
            if (!other)
                continue;
            if (from == other)
                return;
            const float away = fabs(other->x - at->x) + fabs(other->y - at->y);
            if (cards[i] != card && (!best || away < nearest))
            {
                best = other;
                nearest = away;
            }
        }
    }
    if (best)
        mGame->getCardSelector()->choose(best);
}

bool Lesson::isDone(const Step& step) const
{
    if (step.until == UNTIL_READ || step.until == UNTIL_LAST_READ)
        return false;
    if (mGame->didWin())
        return true;
    Player * me = mGame->players[0];
    MTGCardInstance * card = find(step.card);
    const bool myTurn = mGame->currentPlayer == me;
    const GamePhase phase = mGame->getCurrentGamePhase();
    switch (step.until)
    {
    case UNTIL_POINTED:
        return pointsAt(card) || (card && card->isAttacker());
    case UNTIL_HAND_OPEN:
        return !card || card->currentZone != me->game->hand || mGame->mLayers->isHandOpen();
    case UNTIL_IN_PLAY:
        return card && card->currentZone == me->game->inPlay;
    case UNTIL_AIMING:
        return !card || card->defenser || mGame->getCurrentTargetChooser();
    case UNTIL_GONE:
    case UNTIL_BEATEN:
        return !card;
    case UNTIL_CLOSE:
        return mGame->getCardSelector()->GetDrawMode() == DrawMode::kText;
    case UNTIL_FAR:
        return mGame->getCardSelector()->GetDrawMode() == DrawMode::kNormal;
    case UNTIL_ATTACK_STEP:
        return myTurn && phase >= MTG_PHASE_COMBATATTACKERS && phase <= MTG_PHASE_COMBATEND;
    case UNTIL_ATTACKING:
        return card && card->isAttacker();
    case UNTIL_ENEMY_TURN:
        return !myTurn;
    case UNTIL_ENEMY_ATTACKS:
        return card && card->isAttacker() && phase == MTG_PHASE_COMBATBLOCKERS;
    case UNTIL_BLOCKED:
        return !card || card->isBlocked();
    case UNTIL_MY_TURN:
        return myTurn;
    default:
        return false;
    }
}

void Lesson::update(float dt)
{
    mTime += dt;
    mWrong = MAX(0.0f, mWrong - dt);
    mShown = true;
    if (mAgain)
        return;
    int at = mFrom;
    while (mSteps[at].until != UNTIL_END && isDone(mSteps[at]))
        if (!canBeUndone(mSteps[at++].until))
            mFrom = at;
    if (at != mPlaced)
    {
        mPlaced = at;
        if (isAboutCard(mSteps[at].until))
            placeCursor(find(mSteps[at].card));
    }
    if (at != mAt)
    {
        mAt = at;
        mTime = mWrong = 0;
    }
}

bool Lesson::takes(JButton key)
{
    if (key == JGE_BTN_MENU || mOver)
        return false;
    const Step& step = now();
    if (step.until == UNTIL_READ || step.until == UNTIL_LAST_READ)
    {
        if ((key == JGE_BTN_OK || key == JGE_BTN_NONE) && mTime > kFadeIn) //who presses very fast does not skip a sentence unseen
        {
            MenuSound::play(MenuSound::TAB);
            mTime = 0;
            if (mAgain)
                mAgain = false;
            else if (step.until == UNTIL_READ)
                mFrom = mAt + 1;
            else
                mOver = true;
        }
        return true;
    }
    if ((key == phaseButton() && !needsPhases(step.until))
        || (key == JGE_BTN_OK && isAboutCard(step.until) && step.until != UNTIL_POINTED && !pointsAt(find(step.card))))
    {
        mWrong = kNudge;
        return true;
    }
    return false;
}

void Lesson::glowAround(float x, float y, float width, float height) const
{
    Speech::glow(x, y, width, height, mTime, isAboutCard(now().until) ? 50 : 120); //the cursor has to be seen on its way
}

void Lesson::glowOn(MTGCardInstance * card) const
{
    if (!card || !card->view)
        return;
    const Pos * at = card->view;
    const bool lies = fabs(sinf(at->actT)) > 0.7f; //tapped
    const float width = (lies ? CardGui::Height : CardGui::Width) * at->actZ, height = (lies ? CardGui::Width : CardGui::Height) * at->actZ;
    glowAround(at->actX - width / 2, at->actY - height / 2, width, height);
}

void Lesson::render()
{
    const Step& step = now();
    if (!step.text || !*step.text || mOver || !mShown)
        return;
    mShown = false;
    if (step.glow == GLOW_ENEMY)
        glowAround(1, 1, GuiAvatar::Width * 0.9f, GuiAvatar::Height * 0.9f);
    else if (step.glow == GLOW_ME)
        glowAround(SCREEN_WIDTH_F - 1 - GuiAvatar::Width * 0.9f, SCREEN_HEIGHT_F - 1 - GuiAvatar::Height * 0.9f, GuiAvatar::Width * 0.9f, GuiAvatar::Height * 0.9f);
    else if (step.glow == GLOW_CARD)
        glowOn(find(step.card));

    //between the creatures of both players: right of the few there are, and left of the big picture of the chosen card
    const bool toRead = step.until == UNTIL_READ || step.until == UNTIL_LAST_READ;
    const string text = _(step.text);
    const float width = 190, x = mGame->mLayers->isHandOpen() ? 48.0f : 106.0f;
    Speech::say(text, x, 150 - Speech::height(text, width, toRead) / 2, width, mTime, toRead, mWrong);
}
