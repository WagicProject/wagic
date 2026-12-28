#include "PrecompiledHeader.h"

#include "WelcomeScreen.h"
#include "GameApp.h"
#include "Learning.h"
#include "MenuSheet.h"
#include "MenuSound.h"
#include "MTGDeck.h"
#include "PlayerData.h"
#include "Rules.h"

namespace
{
    const struct { const char * name; const char * text; } kAnswers[] = {
        { "Never", "Learn it in six mini duels. Each one takes about a minute, and you win every one." },
        { "Yes, show me the buttons", "One mini duel, just to see how this game is played." },
        { "Skip", "Straight to your first deck. You find the mini duels under Play, Learn whenever you like." }
    };
    const int kAnswerCount = sizeof(kAnswers) / sizeof(*kAnswers);

    //player/starter/<file>.txt: 60 cards of the 7th Edition each
    const struct { const char * file; const char * name; const char * colour; const char * text; } kDecks[] = {
        { "green", "First Forest", "Green", "Big creatures.\n\nElves give you more mana, so your beasts come early. Giant Growth wins the fights.\n\nEasy to play: a good first deck." },
        { "white", "Bright Banner", "White", "Many small creatures that stand together.\n\nKnights and archers fight, griffins fly over the enemy, and Pacifism stops the biggest one." },
        { "blue", "Clear Sky", "Blue", "Creatures that fly, and tricks.\n\nDrakes attack through the air while turtles guard the ground. Unsummon sends a big enemy home." },
        { "black", "Dark Water", "Black", "It kills what stands in its way, and brings back its own dead.\n\nRats and imps slip past the enemy." },
        { "red", "Quick Fire", "Red", "Fast damage.\n\nGoblins attack at once, and fire hits a creature or the enemy. Win before the others are ready." }
    };
    const int kDeckCount = sizeof(kDecks) / sizeof(*kDecks);

    const int kEasyOpponent = 2; //ai/baka/deck2.txt
}

WelcomeScreen::WelcomeScreen(GameApp * app, Page page) :
    mParent(app), mPage(page), mCursor(0), mCursorY(MenuSheet::rowY(0)), mTime(0), mLeaving(false)
{
}

bool WelcomeScreen::isWanted()
{
    return options[Options::INTRODUE].number && !fileExists(options.profileFile("deck1.txt", "", false).c_str());
}

int WelcomeScreen::count() const
{
    return mPage == QUESTION ? kAnswerCount : kDeckCount;
}

void WelcomeScreen::Update(float dt)
{
    mTime += dt;
    const float to = MenuSheet::rowY(mCursor);
    mCursorY += (to - mCursorY) * MIN(1.0f, dt * 18);
    if (mLeaving)
        return;
    const JButton key = JGE::GetInstance()->ReadButton();
    if (key == JGE_BTN_UP || key == JGE_BTN_DOWN)
    {
        mCursor = (mCursor + (key == JGE_BTN_DOWN ? 1 : count() - 1)) % count();
        MenuSound::play(MenuSound::MOVE);
    }
    else if (key == JGE_BTN_OK && mTime > 0.3f)
    {
        MenuSound::play(MenuSound::CHOOSE);
        choose();
    }
    else if (key == JGE_BTN_SEC && mPage == DECKS)
    {
        MenuSound::play(MenuSound::BACK);
        mPage = QUESTION;
        mCursor = 0;
    }
}

void WelcomeScreen::choose()
{
    if (mPage == QUESTION && mCursor < 2)
        learn("attack", mCursor == 1);
    else if (mPage == QUESTION)
    {
        mPage = DECKS;
        mCursor = 0;
        mTime = 0;
    }
    else if (takeDeck(kDecks[mCursor].file))
    {
        DuelSetup setup;
        setup.valid = true;
        setup.deckId = 1;
        setup.opponent = kEasyOpponent;
        mParent->duelSetup = setup;
        leaveTo(GAME_STATE_DUEL);
    }
}

void WelcomeScreen::learn(const string& page, bool alone)
{
    mParent->story = "Learn to play";
    mParent->storyPage = page;
    mParent->storyAlone = alone;
    leaveTo(GAME_STATE_STORY);
}

void WelcomeScreen::leaveTo(int state)
{
    if (Rules * rules = Rules::getRulesByFilename(state == GAME_STATE_STORY ? "story.txt" : "classic.txt"))
        mParent->rules = rules;
    mParent->gameType = mParent->rules->gamemode;
    mParent->players[0] = PLAYER_TYPE_HUMAN;
    mParent->players[1] = PLAYER_TYPE_CPU;
    mLeaving = true;
    mParent->DoTransition(TRANSITION_FADE, state);
}

bool WelcomeScreen::takeDeck(const string& name)
{
    MTGDeck starter(("player/starter/" + name + ".txt").c_str(), MTGCollection());
    if (!starter.totalCards())
        return false;
    MTGDeck collection(options.profileFile(PLAYER_COLLECTION).c_str(), MTGCollection());
    collection.add(&starter);
    collection.save();
    starter.save(options.profileFile("deck1.txt", "", false), false, starter.meta_name, starter.meta_desc);
    options[Options::INTRODUE].number = 0;
    options.save();
    Learning::welcome();
    return true;
}

void WelcomeScreen::Render()
{
    using namespace MenuSheet;
    background();
    title(mPage == QUESTION ? _("Have you played Magic before?") : _("Choose your first deck"));
    panel();
    highlight(mCursorY);
    for (int i = 0; i < count(); ++i)
        row(_(mPage == QUESTION ? kAnswers[i].name : kDecks[i].name), rowY(i), i == mCursor, mPage == QUESTION ? "" : _(kDecks[i].colour));
    infoPanel();
    if (mPage == QUESTION)
        info(_(kAnswers[mCursor].name), "", _(kAnswers[mCursor].text));
    else
        info(_(kDecks[mCursor].name), _(kDecks[mCursor].colour) + "   " + _("60 cards"), _(kDecks[mCursor].text));
    Hints hints;
    hints.add(JGE_BTN_OK, mPage == QUESTION ? _("Choose") : _("Take this deck and play"));
    if (mPage == DECKS)
        hints.back(_("Back"));
}
