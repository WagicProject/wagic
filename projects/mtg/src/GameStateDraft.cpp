#include "PrecompiledHeader.h"

#include "Learning.h"
#include "MenuSound.h"

#include "GameStateDraft.h"
#include "BoosterOpening.h"
#include "DeckDataWrapper.h"
#include "GameApp.h"
#include "GameOptions.h"
#include "GameStateShop.h"
#include "MenuSheet.h"
#include "MTGDeck.h"
#include "PlayerData.h"
#include "Rules.h"

#include <algorithm>

using namespace PanelLook;
using namespace DraftLook;

namespace
{
    const float kFlyTime = 0.28f;
    const float kDealStep = 0.05f, kDealFly = 0.34f, kFoilWait = 0.45f, kFoilFly = 0.5f, kFoilGlow = 1.6f; //the cards of a new pack
    const float kSeat = 62; //the height of the line of an opponent
}

GameStateDraft::GameStateDraft(GameApp * parent) :
    GameState(parent, "draft"), mScreen(PICK), mLeaving(false), mCursor(0), mAge(0), mStill(0), mTime(0), mWait(0),
    mFlyId(0), mFlyX(0), mFlyY(0), mFly(0), mOpening(NULL), mDeal(-1), mLanded(0), mFanfare(false)
{
}

GameStateDraft::~GameStateDraft()
{
    End();
}

string GameStateDraft::file()
{
    return options.profileFile("draft.txt");
}

//About what three packs cost in the shop, without its good and bad days
int GameStateDraft::price()
{
    if (!options["drafts"].number)
        return 0;
    const int packs = Draft::ROUNDS * Constants::PRICE_BOOSTER;
    switch (options[Options::ECON_DIFFICULTY].number)
    {
    case Constants::ECON_EASY:
        return packs / 2;
    case Constants::ECON_HARD:
        return packs * 5 / 2;
    default:
        return packs * 10 / 7;
    }
}

string GameStateDraft::setName(const string& id)
{
    MTGSetInfo * info = setlist.getInfo(setlist[id]);
    return info ? info->getName() : id;
}

string GameStateDraft::status(const Draft& draft)
{
    switch (draft.stage)
    {
    case Draft::PICKING:
        return numbers("Pack %i, card %i", draft.round + 1, draft.pick + 1);
    case Draft::BUILDING:
        return _("Building the deck");
    case Draft::DUELLING:
        return numbers("Duel %i of %i", draft.duel() + 1, Draft::DUELS);
    default:
        return _("The prizes are waiting");
    }
}

void GameStateDraft::keepCards(Draft& draft)
{
    if (draft.kept)
        return;
    if (!keep(draft.picks[0], draft.foilPicks))
        return; //a full memory card: again when the draft is opened
    draft.kept = true;
    draft.save(file());
}

void GameStateDraft::Start()
{
    JRenderer::GetInstance()->EnableVSync(true);
    mLeaving = false;
    mOpening = NULL;
    mFlyId = 0;
    mDeal = -1;
    //After a duel the memory is full of its pictures. The main menu gives them back, but a draft goes from duel to duel without it: at
    //the end there was no room left for the picture of the prize, nor for its cards
    WResourceManager::Instance()->ClearUnlocked();
    const string set = mParent->draftSet;
    mParent->draftSet = "";
    if (set.size())
    {
        //a new one: paid only if it can begin
        PlayerData data(MTGCollection());
        const int cost = price();
        if (data.credits < cost || !mDraft.start(set, (unsigned int) time(0) * 31u + (unsigned int) rand()))
        {
            mDraft = Draft();
            leave(GAME_STATE_MENU);
            return;
        }
        if (cost)
        {
            data.credits -= cost;
            data.save();
            sound("coin_pay.wav");
        }
        GameApp::mycredits = data.credits;
        options["drafts"].number = options["drafts"].number + 1;
        options.save();
        mDraft.save(file());
    }
    else if (!mDraft.load(file()))
    {
        leave(GAME_STATE_MENU);
        return;
    }
    settle();
    mEngine->ResetInput();
}

void GameStateDraft::End()
{
    SAFE_DELETE(mOpening);
    mDraft = Draft();
    mNext.clear();
    mView.close();
}

//The screen that belongs to where the draft stands, and what is due there
void GameStateDraft::settle()
{
    if (mDraft.stage == Draft::PICKING)
    {
        newPack();
        if (!mDraft.pick && mDraft.opened <= mDraft.round)
            openPack();
        else
            enter(PICK);
        return;
    }
    if (!mDraft.kept)
        keepCards(mDraft);
    if (mDraft.stage == Draft::DUELLING && mDraft.duel() == Draft::DUELS)
    {
        mDraft.stage = Draft::FINISHED;
        mDraft.prizes = mDraft.wins();
        mDraft.save(file()); //first: a crash must not give the money twice
        if (mDraft.wins() == Draft::DUELS)
        {
            PlayerData data(MTGCollection());
            data.credits += MONEY_FOR_ALL;
            data.save();
            GameApp::mycredits = data.credits;
            sound("coins.wav");
        }
    }
    enter(mDraft.stage == Draft::BUILDING ? BUILD : TABLE);
}

void GameStateDraft::enter(Screen screen)
{
    mScreen = screen;
    mAge = mStill = 0;
    if (screen == CARDS || screen == BUILD)
    {
        mView.open(&mDraft.picks[0], screen == BUILD ? &mDraft.deck : NULL, &mDraft.brain);
        mView.setFoils(&mDraft.foilPicks);
    }
}

void GameStateDraft::leave(int state)
{
    mLeaving = true;
    mParent->menuPlace = GameApp::MENU_PLACE_PLAY;
    mParent->DoTransition(TRANSITION_FADE, state);
}

void GameStateDraft::newPack()
{
    mCursor = 0;
    mAge = mStill = 0;
    mNext = mDraft.nextPack();
}

/*---------------- pictures -----------------*/

//At most one picture every other frame, so that the buttons never wait: first what is on screen, then the card under the cursor,
//then the pack that comes next
void GameStateDraft::load()
{
    if (mWait > 0)
    {
        --mWait;
        return;
    }
    mWait = 1;
    if (mScreen == PICK || (mScreen == OPENING && mDraft.stage == Draft::PICKING))
    {
        const vector<int>& pack = mDraft.packs[0];
        for (size_t i = 0; i < pack.size(); ++i)
            if (fetch(pack[i], true))
                return;
    }
    else if (mScreen == CARDS || mScreen == BUILD)
    {
        mView.load();
        return;
    }
    else
        return;
    if (mStill < 0.1f)
        return;
    if (selected() && fetch(selected(), false, selected() == mDraft.foils[0]))
        return;
    for (size_t i = 0; i < mNext.size(); ++i)
        if (fetch(mNext[i], true))
            return;
}

/*---------------- the packs -----------------*/

int GameStateDraft::selected() const
{
    return mCursor < mDraft.packs[0].size() ? mDraft.packs[0][mCursor] : 0;
}

//The first card of each round comes out of a pack of one's own: it is torn open, then its cards are laid out
void GameStateDraft::openPack()
{
    mDeal = -1;
    if (options[Options::SKIPPACKOPENING].number)
    {
        mDraft.opened = mDraft.round + 1;
        enter(PICK);
        return;
    }
    WResourceManager::Instance()->ClearUnlocked(); //the cards of the last pack are not needed any more
    vector<BoosterOpening::Pull> pulls;
    const vector<int>& pack = mDraft.packs[0];
    for (size_t i = pack.size(); i > 0; --i) //the rare one, which gives the light its colour, is the last one of a pull
    {
        MTGCard * card = MTGCollection()->getCardById(pack[i - 1]);
        if (!card)
            continue;
        BoosterOpening::Pull pull(card, false);
        pull.foil = pack[i - 1] == mDraft.foils[0];
        pulls.push_back(pull);
    }
    SAFE_DELETE(mOpening);
    mOpening = NEW BoosterOpening(mDraft.set + " Booster", pulls);
    mOpening->onlyWrapper();
    mFlyId = 0;
    enter(OPENING);
}

float GameStateDraft::leavesAt(size_t place) const
{
    const vector<int>& pack = mDraft.packs[0];
    const bool foil = pack[place] == mDraft.foils[0];
    if (foil)
        return kDealStep * pack.size() + kFoilWait; //the last one, when all the others lie there
    size_t before = 0;
    for (size_t i = 0; i < place; ++i)
        if (pack[i] != mDraft.foils[0]) ++before;
    return kDealStep * before;
}

float GameStateDraft::dealEnd() const
{
    const size_t count = mDraft.packs[0].size();
    return mDraft.foils[0] ? kDealStep * count + kFoilWait + kFoilFly + kFoilGlow : kDealStep * count + kDealFly;
}

void GameStateDraft::updateDeal(float dt, JButton key)
{
    mDeal += std::min(dt, 0.05f);
    const vector<int>& pack = mDraft.packs[0];
    int left = 0;
    for (size_t i = 0; i < pack.size(); ++i)
        if (mDeal >= leavesAt(i)) ++left;
    if (left > mLanded && left % 2)
        MenuSound::play(MenuSound::CARD);
    mLanded = left;
    if (mDraft.foils[0] && !mFanfare && !options[Options::NOFOILPARTY].number && mDeal >= kDealStep * pack.size())
    {
        mFanfare = true;
        if (*BoosterOpening::kFoilSound) sound(BoosterOpening::kFoilSound);
    }
    if (key == JGE_BTN_OK || key == JGE_BTN_SEC || mDeal >= dealEnd())
    {
        mDeal = -1;
        mAge = 1; //they do not come in once more
        mStill = 0;
    }
}

//From the pile in the middle, where the wrapper left it, each card flies to its place and turns over on the way
void GameStateDraft::renderDeal()
{
    JRenderer * r = JRenderer::GetInstance();
    const vector<int>& pack = mDraft.packs[0];
    const float middleX = SCREEN_WIDTH_F / 2 + 12, middleY = 126, full = 225;
    const float dark = 1 - mDeal / 0.3f;
    if (dark > 0)
        r->FillRect(0, 0, SCREEN_WIDTH_F, SCREEN_HEIGHT_F, SCREEN_COLOR((int) (215 * dark), 8, 8, 14));
    JQuadPtr back = WResourceManager::Instance()->GetQuad(kGenericCardID);
    const bool party = !options[Options::NOFOILPARTY].number;
    int waiting = 0;
    for (size_t i = 0; i < pack.size(); ++i)
        if (mDeal < leavesAt(i)) ++waiting;
    //what is left of the pile gets smaller, down to the size of the cards on the table
    const float shrink = std::min(1.0f, mDeal / (kDealStep * pack.size()));
    const float pile = full + (120 - full) * shrink * shrink * (3 - 2 * shrink);
    const bool foilWaits = mDraft.foils[0] && waiting == 1;
    for (int pass = 0; pass < 2; ++pass) //the cards that fly are over those that lie there
        for (size_t i = 0; i < pack.size() + 1; ++i)
        {
            float x = middleX, y = middleY, height = pile, squeeze = 1;
            bool face = false, foil = false, flies = false;
            if (i == pack.size())
            {
                if (!waiting || pass) continue;
            }
            else
            {
                foil = pack[i] == mDraft.foils[0];
                const float t = (mDeal - leavesAt(i)) / (foil ? kFoilFly : kDealFly);
                if (t < 0) continue;
                flies = t < 1;
                if (flies != (pass == 1)) continue;
                const float go = flies ? 1 - (1 - t) * (1 - t) * (1 - t) : 1;
                const float homeX = kGridX + (i % GRID) * kStepX + MTG_MINIIMAGE_WIDTH / 2, homeY = kGridY + (i / GRID) * kStepY + MTG_MINIIMAGE_HEIGHT / 2;
                x = middleX + (homeX - middleX) * go;
                y = middleY + (homeY - middleY) * go;
                height = pile + (MTG_MINIIMAGE_HEIGHT - pile) * go;
                face = go > 0.5f;
                squeeze = flies ? fabsf(cosf(go * (float) M_PI)) : 1;
                if (!flies && !foil)
                {
                    renderThumb(pack[i], homeX - MTG_MINIIMAGE_WIDTH / 2, homeY - MTG_MINIIMAGE_HEIGHT / 2, 1, 255);
                    continue;
                }
            }
            if (party && (foil || (i == pack.size() && foilWaits)))
            {
                const float since = mDeal - kDealStep * pack.size(), rest = dealEnd() - mDeal;
                const float light = std::min(1.0f, std::max(0.0f, since) / kFoilWait) * std::min(1.0f, rest / 0.7f);
                JQuadPtr glow = WResourceManager::Instance()->GetQuad("stars");
                if (glow.get())
                {
                    r->SetTexBlend(BLEND_SRC_ALPHA, BLEND_ONE);
                    for (int k = 0; k < 6; ++k)
                    {
                        const float angle = mDeal * 4 + k * (float) M_PI / 3, size = height * 1.1f + 50;
                        glow->SetColor(BoosterOpening::rainbow(k / 6.0f + mDeal * 0.2f, 0.9f * light));
                        r->RenderQuad(glow.get(), x + height * 0.34f * cosf(angle), y + height * 0.47f * sinf(angle), 0, size / glow->mWidth, size / glow->mHeight);
                    }
                    glow->SetColor(ARGB(255, 255, 255, 255));
                    r->SetTexBlend(BLEND_SRC_ALPHA, BLEND_ONE_MINUS_SRC_ALPHA);
                }
            }
            if (face)
            {
                JQuadPtr quad = WResourceManager::Instance()->RetrieveCard(MTGCollection()->getCardById(pack[i]), RETRIEVE_EXISTING, TEXTURE_SUB_THUMB);
                if (!flies || !quad.get())
                {
                    renderThumb(pack[i], x - MTG_MINIIMAGE_WIDTH / 2 * height / MTG_MINIIMAGE_HEIGHT, y - height / 2, height / MTG_MINIIMAGE_HEIGHT, 255, false, foil);
                    continue;
                }
                quad->SetHotSpot(quad->mWidth / 2, quad->mHeight / 2);
                quad->SetColor(ARGB(255, 255, 255, 255));
                r->RenderQuad(quad.get(), x, y, 0, height / quad->mHeight * squeeze, height / quad->mHeight);
            }
            else if (back.get())
            {
                const float width = height * back->mWidth / back->mHeight, border = width * 0.045f;
                r->FillRect(x - width / 2 * squeeze, y - height / 2, width * squeeze, height, SCREEN_COLOR(255, 14, 12, 11));
                back->SetColor(ARGB(255, 255, 255, 255));
                const float hotX = back->mHotSpotX, hotY = back->mHotSpotY;
                back->SetHotSpot(back->mWidth / 2, back->mHeight / 2);
                r->RenderQuad(back.get(), x, y, 0, (width - 2 * border) / back->mWidth * squeeze, (height - 2 * border) / back->mHeight);
                back->SetHotSpot(hotX, hotY);
            }
        }
}

void GameStateDraft::updatePick(JButton key)
{
    const int count = (int) mDraft.packs[0].size();
    int at = (int) mCursor;
    switch (key)
    {
    case JGE_BTN_LEFT:
        at = at % GRID ? at - 1 : std::min(at + GRID - 1, count - 1);
        break;
    case JGE_BTN_RIGHT:
        at = at % GRID == GRID - 1 || at == count - 1 ? at / GRID * GRID : at + 1;
        break;
    case JGE_BTN_UP:
        at = at >= GRID ? at - GRID : (count - 1) / GRID * GRID + at < count ? (count - 1) / GRID * GRID + at : count - 1;
        break;
    case JGE_BTN_DOWN:
        at = at + GRID < count ? at + GRID : at / GRID < (count - 1) / GRID ? count - 1 : at % GRID;
        break;
    case JGE_BTN_PRI:
        at = (int) mDraft.advice();
        break;
    case JGE_BTN_CANCEL:
        if (mDraft.picks[0].size())
        {
            MenuSound::play(MenuSound::TAB);
            enter(CARDS);
        }
        return;
    case JGE_BTN_SEC:
        MenuSound::play(MenuSound::BACK);
        leave(GAME_STATE_MENU);
        return;
    case JGE_BTN_OK:
        if (mAge < 0.35f)
            return; //a second press must not take a card the player has not seen
        mFlyId = selected();
        mFlyX = kGridX + (mCursor % GRID) * kStepX;
        mFlyY = kGridY + (mCursor / GRID) * kStepY;
        mFly = 0;
        mDraft.take(mCursor);
        mDraft.save(file());
        sound("card_draw.wav");
        if (mDraft.stage == Draft::PICKING)
        {
            newPack();
            if (!mDraft.pick)
                openPack();
        }
        else
        {
            mFlyId = 0;
            settle();
        }
        return;
    default:
        return;
    }
    if (at != (int) mCursor)
    {
        mCursor = at;
        MenuSound::play(MenuSound::MOVE);
        mStill = 0;
    }
}

void GameStateDraft::renderPick()
{
    JRenderer * r = JRenderer::GetInstance();
    const vector<int>& pack = mDraft.packs[0];
    MenuSheet::title(setName(mDraft.set), numbers("Pack %i of 3, card %i", mDraft.round + 1, mDraft.pick + 1));
    if (mDeal >= 0)
    {
        renderCounts(mDraft.picks[0], -1);
        renderDeal();
        return;
    }
    for (size_t i = 0; i < pack.size(); ++i)
    {
        const float in = std::max(0.0f, std::min(1.0f, (mAge - 0.012f * i) * 7));
        const float x = kGridX + (i % GRID) * kStepX + (mDraft.round == 1 ? -1 : 1) * 24 * (1 - in), y = kGridY + (i / GRID) * kStepY;
        if (i == mCursor)
            r->FillRect(x - 2.5f, y - 2.5f, MTG_MINIIMAGE_WIDTH + 5, MTG_MINIIMAGE_HEIGHT + 5, gold());
        renderThumb(pack[i], x, y, 1, (int) (255 * in), false, pack[i] == mDraft.foils[0]);
    }
    renderBig(selected(), kBigX, selected() == mDraft.foils[0]);
    renderCounts(mDraft.picks[0], -1);
    if (mFlyId)
    {
        const float t = mFly / kFlyTime, s = t * t * (3 - 2 * t);
        renderThumb(mFlyId, mFlyX + (kSideX + 16 - mFlyX) * s, mFlyY + (70 - mFlyY) * s, 1 - 0.7f * s, (int) (255 * (1 - t * t)));
    }
    MenuSheet::Hints hints;
    hints.add(JGE_BTN_OK, _("Take")).add(JGE_BTN_PRI, _("Suggest"));
    if (mDraft.picks[0].size())
        hints.add(JGE_BTN_CANCEL, _("My cards"));
    hints.back(_("Leave"));
}

/*---------------- the duels -----------------*/

void GameStateDraft::startDuel()
{
    DuelSetup setup;
    setup.valid = true;
    setup.draft = true;
    setup.match = CNOGMENU_ITEM_SINGLE_GAME;
    mParent->duelSetup = setup;
    mParent->rules = NULL;
    for (size_t i = 0; i < Rules::RulesList.size() && !mParent->rules; ++i)
    {
        string name = Rules::RulesList[i]->filename; //in capitals on the PSP
        std::transform(name.begin(), name.end(), name.begin(), ::tolower);
        if (name == "classic.txt" || (name.size() > 12 && name.compare(name.size() - 12, 12, "/classic.txt") == 0))
            mParent->rules = Rules::RulesList[i];
    }
    if (!mParent->rules)
        return;
    mParent->gameType = mParent->rules->gamemode;
    mParent->players[0] = PLAYER_TYPE_HUMAN;
    mParent->players[1] = PLAYER_TYPE_CPU;
    leave(GAME_STATE_DUEL);
}

//One of the packs that were won: its cards belong to the player before it is opened
void GameStateDraft::openPrize()
{
    if (mDraft.prizes <= 0)
        return;
    WResourceManager::Instance()->ClearUnlocked();
    const vector<int> cards = mDraft.makePack();
    MTGDeck pack(MTGCollection());
    for (size_t i = 0; i < cards.size(); ++i)
        pack.add(cards[i]);
    PlayerData data(MTGCollection());
    DeckDataWrapper collection(data.collection);
    const string name = mDraft.set + " Booster";
    mOpening = GameStateShop::openPack(name, &pack, &data, &collection, false);
    data.collection->add(&pack);
    --mDraft.prizes;
    mDraft.save(file());
    data.save();
    if (mOpening)
        mScreen = OPENING;
}

void GameStateDraft::updateTable(JButton key)
{
    const bool finished = mDraft.stage == Draft::FINISHED;
    if (key == JGE_BTN_SEC)
        MenuSound::play(MenuSound::BACK);
    else if (key == JGE_BTN_OK || (key == JGE_BTN_CANCEL && !finished))
        MenuSound::play(MenuSound::CHOOSE);
    if (key == JGE_BTN_SEC && !(finished && !mDraft.prizes))
        leave(GAME_STATE_MENU);
    else if (key == JGE_BTN_CANCEL && !finished)
        enter(BUILD);
    else if (key == JGE_BTN_OK || key == JGE_BTN_SEC)
    {
        if (!finished)
            startDuel();
        else if (mDraft.prizes)
            openPrize();
        else
        {
            Draft::remove(file());
            leave(GAME_STATE_MENU);
        }
    }
}

void GameStateDraft::renderTable()
{
    JRenderer * r = JRenderer::GetInstance();
    const bool finished = mDraft.stage == Draft::FINISHED;
    const int next = mDraft.duel(), wins = mDraft.wins();
    MenuSheet::title(_("Draft"), setName(mDraft.set));
    for (int i = 0; i < Draft::DUELS; ++i)
    {
        const float x = MenuSheet::kLeft, y = MenuSheet::kTop + i * (kSeat + 5);
        SimpleMenu::RenderPanel(x, y, MenuSheet::kListWidth, kSeat);
        if (i == next)
            SimpleMenu::RenderHighlight(x + 3, y + 3, MenuSheet::kListWidth - 6, kSeat - 6);
        JQuadPtr face = WResourceManager::Instance()->RetrieveTempQuad(mDraft.foeAvatar(mDraft.foes[i]), TEXTURE_SUB_AVATAR);
        if (face.get())
        {
            const int light = mDraft.results[i] ? 120 : 255;
            face->SetColor(ARGB(255, light, light, light));
            r->RenderQuad(face.get(), x + 9, y + 6, 0, 35 / face->mWidth, 50 / face->mHeight);
            face->SetColor(ARGB(255, 255, 255, 255));
        }
        write(mDraft.foeName(mDraft.foes[i]), x + 54, y + 13, 1.3f, i == next ? white() : grey());
        const int result = mDraft.results[i];
        write(result > 0 ? _("You won") : result < 0 ? _("You lost") : i == next ? _("Next duel") : _("Later"), x + 54, y + 34, 1.05f,
            result > 0 ? gold() : result < 0 ? SCREEN_COLOR(255, 214, 120, 98) : grey());
    }

    MenuSheet::infoPanel();
    const float x = MenuSheet::kInfoX + 12, width = MenuSheet::kInfoWidth - 24;
    float y = MenuSheet::kTop + 10;
    write(finished ? numbers("You won %i of 3", wins) : _("The prizes"), x, y, 1.4f, gold(), JGETEXT_LEFT, width);
    y += 24;
    r->FillRect(x, y, width, 1, SCREEN_COLOR(160, 92, 84, 66));
    y += 9;
    static const char * const prizes[] = { "1 pack", "2 packs", "3 packs and $%i" };
    for (int i = 0; i < Draft::DUELS; ++i, y += 20)
    {
        const bool reached = wins > i, possible = i < wins + Draft::DUELS - next;
        const PIXEL_TYPE color = reached ? gold() : possible ? white() : grey(110);
        write(numbers(i ? "%i wins" : "%i win", i + 1), x, y, 1.1f, color);
        write(numbers(prizes[i], MONEY_FOR_ALL), x + 70, y, 1.1f, color, JGETEXT_LEFT, width - 70);
    }
    y += 6;
    string text;
    if (!finished)
        text = _("The three opponents play the decks they drafted at your table. The cards you took are already in your collection.");
    else if (mDraft.prizes)
        text = numbers(mDraft.prizes == 1 ? "One pack is waiting for you." : "%i packs are waiting for you.", mDraft.prizes);
    else
        text = wins ? _("Everything is in your collection now. Well played!") : _("No prize this time, but the cards you took are yours.");
    y = paragraph(text, x, y, width);
    if (!finished)
    {
        y += 8;
        write(_("Your deck"), x, y, 1.05f, grey());
        renderColors(mDraft.deck, x + 76, y + 7);
    }
    MenuSheet::Hints hints;
    hints.add(JGE_BTN_OK, finished ? mDraft.prizes ? _("Open a pack") : _("Done") : _("Start duel"));
    if (!finished)
        hints.add(JGE_BTN_CANCEL, _("Change deck"));
    if (!finished || mDraft.prizes)
        hints.back(_("Leave"));
}

/*---------------- all of it -----------------*/

void GameStateDraft::Update(float dt)
{
    if (mLeaving)
        return;
    mTime += dt;
    mAge += dt;
    mStill += dt;
    mView.update(dt);
    if (mFlyId && (mFly += dt) >= kFlyTime)
        mFlyId = 0;
    mTip.say(Learning::leads() && !Learning::has(Learning::SAW_DRAFT) && mScreen == PICK && mDeal < 0 ? "This is a draft. Take one card, and the rest goes to the next player. Stay with one or two colours: you build a deck from these cards." : NULL, true);
    mTip.update(dt);
    if (mTip.waits())
    {
        while (const JButton key = mEngine->ReadButton())
            if (mTip.reads(key))
                Learning::done(Learning::SAW_DRAFT);
        return;
    }
    const JButton key = mEngine->ReadButton();
    if (mScreen == OPENING)
    {
        mOpening->Update(dt, key, mEngine->GetButtonState(JGE_BTN_OK));
        const bool drafting = mDraft.stage == Draft::PICKING;
        if (drafting && mOpening->isSealed())
            load(); //the small pictures, before the wrapper moves
        if (!mOpening->isFinished())
            return;
        SAFE_DELETE(mOpening);
        if (!drafting)
        {
            enter(TABLE);
            return;
        }
        mDraft.opened = mDraft.round + 1;
        mDraft.save(file());
        enter(PICK);
        mDeal = 0;
        mLanded = 0;
        mFanfare = false;
        return;
    }
    if (mScreen == PICK && mDeal >= 0)
        updateDeal(dt, key);
    else if (mScreen == PICK)
        updatePick(key);
    else if (mScreen == TABLE)
        updateTable(key);
    else
        switch (mView.press(key))
        {
        case DraftView::LEAVE:
            if (mScreen == CARDS)
                enter(PICK);
            else
                leave(GAME_STATE_MENU);
            break;
        case DraftView::READY:
            mDraft.stage = Draft::DUELLING;
            mDraft.save(file());
            enter(TABLE);
            break;
        case DraftView::CHANGED:
            mDraft.save(file());
            break;
        default:
            break;
        }
    if (!mLeaving)
        load();
}

void GameStateDraft::Render()
{
    if (mScreen == OPENING && mOpening)
    {
        JRenderer::GetInstance()->ClearScreen(ARGB(255, 0, 0, 0));
        renderParchment(110);
        mOpening->Render();
        return;
    }
    MenuSheet::background(mScreen == TABLE ? 0 : 60);
    if (mDraft.stage == Draft::NONE)
        return;
    if (mScreen == PICK)
    {
        renderPick();
        mTip.render(120, 90, 240);
    }
    else if (mScreen == TABLE)
        renderTable();
    else
        mView.render(numbers("Pack %i of 3, card %i", mDraft.round + 1, mDraft.pick + 1));
}
