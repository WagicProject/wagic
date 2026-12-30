/*
 The shop is where the player can buy cards, decks...
 */
#include "PrecompiledHeader.h"
#include "MenuSound.h"
#include "TranslateKeys.h"
#include "Learning.h"

#include <JRenderer.h>
#include "GameStateShop.h"
#include "Binders.h"
#include "GameStateBinders.h"
#include "GameStateMenu.h"
#include "GameApp.h"
#include "MTGDeck.h"
#include "MTGPack.h"
#include "Translate.h"
#include "TestSuiteAI.h"

#include <hge/hgedistort.h>
#include "WFont.h"

float GameStateShop::_x1[] = { 79, 19, 27, 103, 154, 187, 102, 144, 198, 133, 183 };
float GameStateShop::_y1[] = { 150, 194, 222, 167, 164, 156, 195, 190, 175, 220, 220 };

float GameStateShop::_x2[] = { 103, 48, 74, 135, 183, 215, 138, 181, 231, 171, 225 };
float GameStateShop::_y2[] = { 155, 179, 218, 165, 166, 155, 195, 186, 177, 225, 216 };

float GameStateShop::_x3[] = { 48, 61, 9, 96, 139, 190, 81, 146, 187, 97, 191 };
float GameStateShop::_y3[] = { 164, 205, 257, 184, 180, 170, 219, 212, 195, 251, 252 };

float GameStateShop::_x4[] = { 76, 90, 65, 131, 171, 221, 123, 187, 225, 141, 237 };
float GameStateShop::_y4[] = { 169, 188, 250, 182, 182, 168, 220, 208, 198, 259, 245 };


namespace
{
#ifndef TOUCH_ENABLED
    float kPspIconScaleFactor = 0.5f;
#endif // TOUCH_ENABLED
    std::string kOtherCardsString(": Other cards");
    std::string kCreditsString("$");
    const int kDreamSlot = 0, kDreamCards = 15, kDreamStock = 5, kDreamPrice = 3000;

    //A menu that the cross closes, as everywhere else
    class ShopMenu: public SimpleMenu
    {
    public:
        ShopMenu(JGE * jge, WResourceManager * resources, int id, JGuiListener * listener, int font, int x, int y, const char * title = "") :
            SimpleMenu(jge, resources, id, listener, font, static_cast<float>(x), static_cast<float>(y), title)
        {
            mCancelButton = JGE_BTN_SEC;
        }
    };
}


BoosterDisplay::BoosterDisplay(int id, GameObserver* game, int x, int y, JGuiListener * listener, TargetChooser * tc,
                int nb_displayed_items) :
    CardDisplay(id, game, x, y, listener, tc, nb_displayed_items)
{
}

bool BoosterDisplay::CheckUserInput(JButton key)
{
    if (JGE_BTN_UP == key || JGE_BTN_DOWN == key || JGE_BTN_PRI == key)
        return false;

    return CardDisplay::CheckUserInput(key);

}

GameStateShop::GameStateShop(GameApp* parent) :
    GameState(parent, "shop")
{
    menu = NULL;
    boosterDisplay = NULL;
    boosterOpening = NULL;
    mFoilReward = NULL;
    mDreamFoils = 0;
    srcCards = NULL;
    shopMenu = NULL;
    bigDisplay = NULL;
    myCollection = NULL;
    packlist = NULL;
    pricelist = NULL;
    playerdata = NULL;
    booster = NULL;
    lightAlpha = 0;
    filterMenu = NULL;
    alphaChange = 0;
    for (int i = 0; i < SHOP_ITEMS; i++)
    {
        mPrices[i] = 0;
        mCounts[i] = 0;
    }
    mTouched = false;

    kOtherCardsString = _(kOtherCardsString);
    kCreditsString = _(kCreditsString);
    
    cycleCardsButton = NEW InteractiveButton(NULL, kCycleCardsButtonId, Fonts::MAIN_FONT, "New Cards", SCREEN_WIDTH_F - 110, SCREEN_HEIGHT_F - 20, JGE_BTN_PRI);
    
    showCardListButton = NEW InteractiveButton(NULL, kShowCardListButtonId, Fonts::MAIN_FONT, "Back", SCREEN_WIDTH_F - 170, SCREEN_HEIGHT_F - 20, JGE_BTN_SEC);
    shopMenuButton = NEW InteractiveButton(NULL, kMenuButtonId, Fonts::MAIN_FONT, "Menu", SCREEN_WIDTH_F - 45, SCREEN_HEIGHT_F - 20, JGE_BTN_MENU);
    disablePurchase = false;
    clearInput = false;
}

GameStateShop::~GameStateShop()
{
    SAFE_DELETE( cycleCardsButton );
    SAFE_DELETE( showCardListButton );
    SAFE_DELETE( shopMenuButton );
    End();
}

void GameStateShop::Create()
{
}

void GameStateShop::Start()
{
    WResourceManager::Instance()->PlaySample("shop_bell.wav"); //the bell over the door
    menu = NULL;
    mTouched = false;
    mJustBought = false;
    mGrumble.reset();
    mStage = STAGE_FADE_IN;
    needLoad = true;
    booster = NULL;
    srcCards = NEW WSrcUnlockedCards(0);
    srcCards->setElapsed(15);
    srcCards->addFilter(NEW WCFilterNOT(NEW WCFilterRarity("T")));
    srcCards->addFilter(NEW WCFilterNOT(NEW WCFilterSet(MTGSets::INTERNAL_SET)));

    shopMenu = NEW WGuiMenu(JGE_BTN_DOWN, JGE_BTN_UP, true, &bigSync);
    MTGAllCards * ac = MTGCollection();
    playerdata = NEW PlayerData(ac);
    myCollection = NEW DeckDataWrapper(playerdata->collection);
    pricelist = NEW PriceList("settings/prices.dat", ac);
    for (int i = 0; i < SHOP_SLOTS; i++)
    {
        WGuiCardDistort * dist;
        if (i < BOOSTER_SLOTS)
            dist = NEW WGuiCardDistort(NULL, true);
        else
        {
            dist = NEW WGuiCardDistort(srcCards, true);
            dist->mOffset.setOffset(i - BOOSTER_SLOTS);
        }
        dist->xy = WDistort(_x1[i], _y1[i], _x2[i], _y2[i], _x3[i], _y3[i], _x4[i], _y4[i]);
        shopMenu->Add(NEW WGuiButton(dist, -102, i, this));
    }
    shopMenu->Entering(JGE_BTN_NONE);

    if (!bigDisplay)
    {
        bigDisplay = NEW WGuiCardImage(srcCards);
        bigDisplay->mOffset.Hook(&bigSync);
        bigDisplay->mOffset.setOffset(-BOOSTER_SLOTS);
        bigDisplay->setX(385);
        bigDisplay->setY(135);
    }

#if !defined (PSP)
    GameApp::playMusic("Track2.mp3"); // Added music for shop.
#endif

    JRenderer::GetInstance()->EnableVSync(true);

    packlist = NEW MTGPacks();
    packlist->loadAll();
    load();
}

string GameStateShop::descPurchase(int controlId, bool tiny)
{
    char buffer[4096];
    string name;
    if (controlId < BOOSTER_SLOTS)
    {
        name = mBooster[controlId].getName();
    }
    else
    {
        MTGCard * c = srcCards->getCard(controlId - BOOSTER_SLOTS);
        if (!c)
            return "";
        name = _(c->data->getName());
    }
    if (mInventory[controlId] <= 0)
    {
        if (tiny)
            return _("SOLD OUT");
        else
            sprintf(buffer, _("%s : SOLD OUT").c_str(), name.c_str());
        return buffer;
    }

    if (tiny)
    {
        if (controlId < BOOSTER_SLOTS || mCounts[controlId] == 0)
            return name;

        sprintf(buffer, _("%s (%i)").c_str(), name.c_str(), mCounts[controlId]);
        return buffer;
    }
    switch (options[Options::ECON_DIFFICULTY].number)
    {
    case Constants::ECON_HARD:
    case Constants::ECON_NORMAL:
        if (mCounts[controlId] < 1)
            sprintf(buffer, _("%s").c_str(), name.c_str());
        else
            sprintf(buffer, _("%s (%i)").c_str(), name.c_str(), mCounts[controlId]);
        break;
    default:
        if (mCounts[controlId] < 1)
            sprintf(buffer, _("%s : $%i").c_str(), name.c_str(), mPrices[controlId]);
        else
            sprintf(buffer, _("%s (%i) : $%i").c_str(), name.c_str(), mCounts[controlId], mPrices[controlId]);
        break;
    }
    return buffer;
}
void GameStateShop::beginPurchase(int controlId)
{
    WFont * mFont = WResourceManager::Instance()->GetWFont(Fonts::MENU_FONT);
    mFont->SetScale(SCALE_NORMAL);
    SAFE_DELETE(menu);
    if (mInventory[controlId] <= 0)
    {
        menu = NEW ShopMenu(JGE::GetInstance(), WResourceManager::Instance(), -145, this, Fonts::MENU_FONT, SCREEN_WIDTH - 300, SCREEN_HEIGHT / 2, _("Sold Out").c_str());
        menu->Add(-1, "Ok");
    }
    else if (playerdata->credits - mPrices[controlId] < 0)
    {
        char buf[512]; //what it costs, and how much to save
        snprintf(buf, sizeof(buf), _("Costs $%i, you need $%i more").c_str(), mPrices[controlId], mPrices[controlId] - playerdata->credits);
        menu = NEW ShopMenu(JGE::GetInstance(), WResourceManager::Instance(), -145, this, Fonts::MENU_FONT, SCREEN_WIDTH - 300, SCREEN_HEIGHT / 2, buf);
        menu->Add(-1, "Ok");
        if (options[Options::CHEATMODE].number)
        {
            menu->Add(-2, _("Steal it").c_str());
        }
    }
    else
    {
        char buf[512];
        if (controlId < BOOSTER_SLOTS)
            sprintf(buf, _("Purchase Booster: $%i").c_str(), mPrices[controlId]);
        else
            sprintf(buf, _("Purchase Card: $%i").c_str(), mPrices[controlId]);
        menu = NEW ShopMenu(JGE::GetInstance(), WResourceManager::Instance(), -145, this, Fonts::MENU_FONT, SCREEN_WIDTH - 300, SCREEN_HEIGHT / 2, buf);

        menu->Add(controlId, "Yes");
        menu->Add(-1, "No");
    }
}
void GameStateShop::cancelCard(int controlId)
{
    //Update prices
    MTGCard * c = srcCards->getCard(controlId - BOOSTER_SLOTS);
    if (!c || !c->data || playerdata->credits - mPrices[controlId] < 0)
        return; //We only care about their opinion if they /can/ buy it.

    int price = mPrices[controlId];
    int rnd;
    switch (options[Options::ECON_DIFFICULTY].number)
    {
    case Constants::ECON_HARD:
        rnd = rand() % 10;
        break;
    case Constants::ECON_EASY:
        rnd = rand() % 50;
        break;
    default:
        rnd = rand() % 25;
        break;
    }
    price = price - (rnd * price) / 100;
    if (price < pricelist->getPrice(c)) //filters have a tendancy to increase the price instead of lowering it!
        pricelist->setPrice(c, price);
    //Prices do not immediately go down when you ignore something.
    return;
}
void GameStateShop::cancelBooster(int)
{
    return; //TODO FIXME Tie boosters into pricelist.
}
void GameStateShop::purchaseCard(int controlId)
{
    MTGCard * c = srcCards->getCard(controlId - BOOSTER_SLOTS);
    if (!c || !c->data || playerdata->credits - mPrices[controlId] < 0 || (c && c->getRarity() == Constants::RARITY_T))//cant buy tokens....
        return;
    myCollection->Add(c);
    int price = mPrices[controlId];
    pricelist->setPrice(c->getMTGId(), price); // In case they changed their minds after cancelling.
    playerdata->credits -= price;
    GameApp::mycredits = playerdata->credits;
    if (options[Options::SFXVOLUME].number > 0) WResourceManager::Instance()->PlaySample("coin_pay.wav");
    //Update prices
    int rnd;
    switch (options[Options::ECON_DIFFICULTY].number)
    {
    case Constants::ECON_HARD:
        rnd = rand() % 50;
        break;
    case Constants::ECON_EASY:
        rnd = rand() % 10;
        break;
    default:
        rnd = rand() % 25;
        break;
    }
    price = price + (rnd * price) / 100;
    pricelist->setPrice(c->getMTGId(), price);
    mPrices[controlId] = pricelist->getPurchasePrice(c->getMTGId()); //Prices go up immediately.
    mInventory[controlId]--;
    updateCounts();
    mTouched = true;
    if (Learning::leads() && !Learning::has(Learning::CARD_BOUGHT))
    {
        Learning::remember(options.seenTips | (1 << Learning::CARD_BOUGHT), c->getMTGId());
        mJustBought = true;
    }
    menu->Close();
}
//What a new player hears here, once: a pack as a gift, what is in it, and how to buy a single card
void GameStateShop::teach()
{
    if (!Learning::leads() || mStage != STAGE_SHOP_SHOP || menu || boosterOpening)
        mTip.say(NULL);
    else if (!Learning::has(Learning::PACK_OPENED))
        mTip.say("Here you spend the money you win. Your first pack is a gift: open it with {ok}!");
    else if (boosterDisplay)
        mTip.say(
#ifdef PSP
            mRarityTip || mFoilTip ? NULL :
#endif
            Learning::has(Learning::CARD_BOUGHT) ? NULL : "These cards are yours now. {back} puts them away.");
    else if (!Learning::has(Learning::CARD_BOUGHT))
        mTip.say("You can buy a single card, too. Choose one in the colour of your deck, and press {ok}.");
    else
        mTip.say(mJustBought ? "It is yours! Next, put it into your deck. {back} leaves the shop." : NULL);
}

void GameStateShop::openGift()
{
    const int price = mPrices[0];
    mPrices[0] = 0;
    purchaseBooster(0);
    mPrices[0] = price;
    Learning::done(Learning::PACK_OPENED);
}

void GameStateShop::purchaseBooster(int controlId)
{
    if (playerdata->credits - mPrices[controlId] < 0)
    {
        MenuSound::play(MenuSound::DENIED);
        return;
    }
    playerdata->credits -= mPrices[controlId];
    GameApp::mycredits = playerdata->credits;
    if (options[Options::SFXVOLUME].number > 0) WResourceManager::Instance()->PlaySample("coin_pay.wav");
    mInventory[controlId]--;
    SAFE_DELETE(booster);
    deleteDisplay();
    booster = NEW MTGDeck(MTGCollection());
    boosterDisplay = NEW BoosterDisplay(12, NULL, SCREEN_WIDTH - 255, SCREEN_HEIGHT-65, this, NULL, 7);
    const bool dream = mBooster[controlId].isDream();
    if (dream)
    {
        vector<MTGCard *> cards;
        missingFoils(&cards);
        for (size_t i = 0; i < cards.size(); ++i)
            booster->add(cards[i]);
    }
    else
        mBooster[controlId].addToDeck(booster, srcCards);

    string sort = mBooster[controlId].getSort();
    DeckDataWrapper * ddw = NEW DeckDataWrapper(booster);
    if (sort == "alpha")
        ddw->Sort(WSrcCards::SORT_ALPHA);
    else if (sort == "collector")
        ddw->Sort(WSrcCards::SORT_COLLECTOR);
    else
        ddw->Sort(WSrcCards::SORT_RARITY);

    for (int x = 0; x < ddw->Size(); x++)
    {
        MTGCard * c = ddw->getCard(x);
        for (int copies = 0; copies < ddw->count(c); ++copies)
        {
            MTGCardInstance * ci = NEW MTGCardInstance(c, NULL);
            boosterDisplay->AddCard(ci);
            subBooster.push_back(ci);
        }
    }
    SAFE_DELETE(ddw);
    startOpening(mBooster[controlId].getId(), dream);
    if (dream)
        stockDream(controlId);

    myCollection->loadMatches(booster);
    mTouched = true;
    save(true);
    if (Learning::has(Learning::PACK_OPENED)) //a second pack, with their own money: they know how to buy
        Learning::done(Learning::CARD_BOUGHT);
    if (menu)
        menu->Close();
}

static int revealRank(const MTGCard * card)
{
    switch (card->getRarity())
    {
    case Constants::RARITY_M:
        return 4;
    case Constants::RARITY_R:
    case Constants::RARITY_S:
        return 3;
    case Constants::RARITY_U:
        return 2;
    case Constants::RARITY_L:
        return 0;
    default:
        return 1;
    }
}

static bool isRevealedBefore(const BoosterOpening::Pull& a, const BoosterOpening::Pull& b)
{
    return revealRank(a.card) < revealRank(b.card);
}

//Must be called before the cards of the booster are added to the collection
void GameStateShop::startOpening(const string& name, bool dream)
{
    SAFE_DELETE(boosterOpening);
    boosterOpening = openPack(name, booster, playerdata, myCollection, dream, &mFoilReward, &mDreamFoils);
}

BoosterOpening * GameStateShop::openPack(const string& name, MTGDeck * booster, PlayerData * playerdata, DeckDataWrapper * myCollection, bool dream,
    MTGCard ** foilReward, int * dreamFoils)
{
    MTGCard * foil = NULL;

    //the binders show which cards arrived since the player last looked
    vector<int> newCards;
    vector<MTGCard *> foilCandidates;
    std::set<int>& foils = playerdata->collection->foilPrintings;
    for (map<int, int>::iterator it = booster->cards.begin(); it != booster->cards.end(); ++it)
    {
        if (it->second <= 0) continue;
        MTGCard * card = booster->getCardById(it->first);
        if (!card) continue;
        const int id = card->getMTGId();
        if (!myCollection->countByName(card))
            newCards.push_back(id);
        if (id > 0 && card->getRarity() != Constants::RARITY_T && !foils.count(id))
            foilCandidates.push_back(card);
    }
    BinderData::noteNewCards(newCards);

    // The finish belongs to this printing. Earn it at purchase, even if the reveal is skipped.
    if (dream)
    {
        for (size_t i = 0; i < foilCandidates.size(); ++i)
            foils.insert(foilCandidates[i]->getMTGId());
        if (dreamFoils) *dreamFoils = (int) foilCandidates.size();
    }
    else if (!foilCandidates.empty() && (rand() % 6 == 0
        ))
    {
        foil = foilCandidates[rand() % foilCandidates.size()];
        foils.insert(foil->getMTGId());
        if (foilReward) *foilReward = foil;
    }

    if (options[Options::SKIPPACKOPENING].number)
        return NULL;

    //what the binders of these sets hold so far
    std::set<int> owned;
    for (map<int, int>::iterator it = playerdata->collection->cards.begin(); it != playerdata->collection->cards.end(); ++it)
        if (it->second > 0) owned.insert(it->first);

    vector<BoosterOpening::Pull> pulls;
    for (map<int, int>::iterator it = booster->cards.begin(); it != booster->cards.end(); ++it)
    {
        MTGCard * card = booster->getCardById(it->first);
        if (!card)
            continue;
        bool isNew = !myCollection->countByName(card);
        for (int copies = 0; copies < it->second; ++copies)
        {
            BoosterOpening::Pull pull(card, isNew && copies == 0);
            pull.foil = dream || (card == foil && copies == 0);
            pull.toBinder = copies == 0 && GameStateBinders::holds(card) && !owned.count(it->first);
            pulls.push_back(pull);
        }
    }
    std::random_shuffle(pulls.begin(), pulls.end());
    std::stable_sort(pulls.begin(), pulls.end(), isRevealedBefore);
    BoosterOpening * opening = NEW BoosterOpening(name, pulls);

    map<int, std::pair<int, int> > binders; //of each set in the pack: cards the player has, cards in all
    for (size_t i = 0; i < pulls.size(); ++i)
        if (pulls[i].toBinder) binders[pulls[i].card->setId] = std::make_pair(0, 0);
    MTGAllCards * all = MTGCollection();
    for (map<int, MTGCard *>::iterator it = all->collection.begin(); it != all->collection.end() && binders.size(); ++it)
    {
        map<int, std::pair<int, int> >::iterator binder = binders.find(it->second->setId);
        if (binder == binders.end() || !GameStateBinders::holds(it->second)) continue;
        ++binder->second.second;
        if (owned.count(it->first)) ++binder->second.first;
    }
    for (map<int, std::pair<int, int> >::iterator it = binders.begin(); it != binders.end(); ++it)
        opening->addBinder(it->first, it->second.first, it->second.second);
    return opening;
}

//How many cards of the binders the player has no foil of. "some": as many of them as fit in a pack, picked at random
int GameStateShop::missingFoils(vector<MTGCard *> * some) const
{
    const std::set<int>& foils = playerdata->collection->foilPrintings;
    MTGAllCards * all = MTGCollection();
    int count = 0;
    for (map<int, MTGCard *>::iterator it = all->collection.begin(); it != all->collection.end(); ++it)
    {
        if (!GameStateBinders::holds(it->second) || foils.count(it->first)) continue;
        ++count;
        if (!some) continue;
        //each has the same chance, and one pass is enough
        if ((int) some->size() < kDreamCards)
        {
            some->push_back(it->second);
            continue;
        }
        const int place = (int) (((unsigned int) rand() * 32768u + (unsigned int) rand()) % (unsigned int) count);
        if (place < kDreamCards) (*some)[place] = it->second;
    }
    return count;
}

//One for each pack the missing foils still fill. None: it stays there, sold out
void GameStateShop::stockDream(int slot)
{
    mInventory[slot] = std::min(kDreamStock, (missingFoils() + kDreamCards - 1) / kDreamCards);
}

int GameStateShop::purchasePrice(int offset)
{
    MTGCard * c = NULL;
    if (!pricelist || !srcCards || (c = srcCards->getCard(offset)) == NULL)
        return 0;
    float price = (float) pricelist->getPurchasePrice(c->getMTGId());
    int filteradd = srcCards->Size(true);
    filteradd = ((filteradd - srcCards->Size()) / filteradd);

    switch (options[Options::ECON_DIFFICULTY].number)
    {
    case Constants::ECON_EASY:
        filteradd /= 2;
        break;
    case Constants::ECON_HARD:
        filteradd *= 2;
        break;
    default:
        break;
    }
    return (int) (price + price * (filteradd * srcCards->filterFee()));
}
void GameStateShop::updateCounts()
{
    for (int i = BOOSTER_SLOTS; i < SHOP_ITEMS; i++)
    {
        MTGCard * c = srcCards->getCard(i - BOOSTER_SLOTS);
        if (!c)
            mCounts[i] = 0;
        else
            mCounts[i] = myCollection->countByName(c);
    }
}
void GameStateShop::load()
{
    for (int i = 0; i < BOOSTER_SLOTS; i++)
    {
        mBooster[i].randomize(packlist);
        mInventory[i] = 1 + rand() % mBooster[i].maxInventory();
        mPrices[i] = pricelist->getOtherPrice(mBooster[i].basePrice());
    }
    if (options[Options::AWARD_ALLSETS].number)
    {
        mBooster[kDreamSlot].makeDream();
        mPrices[kDreamSlot] = pricelist->getOtherPrice(mBooster[kDreamSlot].basePrice());
        stockDream(kDreamSlot);
    }
    for (int i = BOOSTER_SLOTS; i < SHOP_ITEMS; i++)
    {
        MTGCard * c = NULL;
        if ((c = srcCards->getCard(i - BOOSTER_SLOTS)) == NULL)
        {
            mPrices[i] = 0;
            mCounts[i] = 0;
            mInventory[i] = 0;
            continue;
        }
        mPrices[i] = purchasePrice(i - BOOSTER_SLOTS);
        mCounts[i] = myCollection->countByName(c);
        switch (c->getRarity())
        {
        case Constants::RARITY_C:
            mInventory[i] = 2 + rand() % 8;
            break;
        case Constants::RARITY_L:
            mInventory[i] = 100;
            break;
        default: //We're using some non-coded rarities (S) in cards.dat.
        case Constants::RARITY_U:
            mInventory[i] = 1 + rand() % 5;
            break;
        case Constants::RARITY_R:
            mInventory[i] = 1 + rand() % 2;
            break;
        }

    }
}
void GameStateShop::save(bool force)
{
    if (mTouched || force)
    {
        if (myCollection)
            myCollection->Rebuild(playerdata->collection);
        if (playerdata)
            playerdata->save();
        if (pricelist)
            pricelist->save();
    }
    mTouched = false;
}
void GameStateShop::End()
{
    save();
    JRenderer::GetInstance()->EnableVSync(false);

    SAFE_DELETE(shopMenu);
    SAFE_DELETE(bigDisplay);
    SAFE_DELETE(srcCards);
    SAFE_DELETE(playerdata);
    SAFE_DELETE(pricelist);
    SAFE_DELETE(myCollection);
    SAFE_DELETE(booster);
    SAFE_DELETE(filterMenu);
    SAFE_DELETE(packlist);
    deleteDisplay();

    SAFE_DELETE(menu);
}

void GameStateShop::Destroy()
{
}
void GameStateShop::beginFilters()
{
    if (!filterMenu)
    {
        filterMenu = NEW WGuiFilters("Ask about...", srcCards);
        filterMenu->setY(2);
        filterMenu->setHeight(SCREEN_HEIGHT - 2);
    }
    mStage = STAGE_ASK_ABOUT;
    filterMenu->Entering(JGE_BTN_NONE);
}
void GameStateShop::Update(float dt)
{
    if (menu && menu->isClosed())
        SAFE_DELETE(menu);
    srcCards->Update(dt);
    mGrumble.update(dt);
    teach();
    mTip.update(dt);
    if (!options[Options::CLASSICPACKS].number && !menu && !boosterOpening)
        mPackTilt.update(dt, mEngine->GetAnalogX(), mEngine->GetAnalogY());
    alphaChange = 25 - static_cast<int>((float) (rand() - 1) / (RAND_MAX) * 50.0f);
    lightAlpha += alphaChange;
    if (lightAlpha < 0)
        lightAlpha = 0;
    if (lightAlpha > 50)
        lightAlpha = 50;

    JButton btn;
    switch (mStage)
    {
    case STAGE_SHOP_PURCHASE:
        if (menu)
            menu->Update(dt);
        beginPurchase(mBuying);
        mStage = STAGE_SHOP_SHOP;
        break;
    case STAGE_SHOP_MENU:
        if (menu)
            menu->Update(dt);
        else
        {
            menu = NEW ShopMenu(JGE::GetInstance(), WResourceManager::Instance(), 11, this, Fonts::MENU_FONT, SCREEN_WIDTH / 2 - 100, 20);
            menu->Add(22, _("Ask about...").c_str());
            if (options[Options::CHEATMODE].number)
                menu->Add(-2, _("Steal $2,000").c_str());
            menu->Add(12, _("Save And Exit").c_str());
            menu->Add(kCancelMenuID, _("Cancel").c_str());
        }
        break;
    case STAGE_ASK_ABOUT:
        if (options.keypadActive())
        {
            options.keypadUpdate(dt); //writing what to search for in a list of the filters
            return;
        }
        btn = mEngine->ReadButton();
        if (menu && !menu->isClosed())
        {
            menu->CheckUserInput(btn);
            menu->Update(dt);
            return;
        }
        if (filterMenu)
        {
            if (btn == JGE_BTN_CTRL)
            {
                needLoad = filterMenu->Finish();
                filterMenu->Update(dt);
                return;
            }
            if (filterMenu->isFinished())
            {
                if (needLoad)
                {
                    srcCards->addFilter(NEW WCFilterNOT(NEW WCFilterRarity("T")));
                    srcCards->addFilter(NEW WCFilterNOT(NEW WCFilterSet(MTGSets::INTERNAL_SET)));
                    if (!srcCards->Size())
                    {
                        srcCards->clearFilters(); //Repetition of check at end of filterMenu->Finish(), for the token removal
                        srcCards->addFilter(NEW WCFilterNOT(NEW WCFilterRarity("T")));
                        srcCards->addFilter(NEW WCFilterNOT(NEW WCFilterSet(MTGSets::INTERNAL_SET)));
                    }
                    load();
                }
                mStage = STAGE_SHOP_SHOP;
            }
            else
            {
                filterMenu->CheckUserInput(btn);
                filterMenu->Update(dt);
            }
            return;
        }
        break;
    case STAGE_SHOP_SHOP:
        btn = mEngine->ReadButton();
        if (menu && !menu->isClosed())
        {
            menu->CheckUserInput(btn);
            menu->Update(dt);
            return;
        }
        if (boosterOpening)
        {
            boosterOpening->Update(dt, btn, mEngine->GetButtonState(JGE_BTN_OK));
            if (boosterOpening->isFinished())
                SAFE_DELETE(boosterOpening);
            return;
        }
#ifdef PSP
        // The summary is reached whether the pack was opened, skipped or fast-forwarded.
        if (boosterDisplay && !mPackChecked)
        {
            mPackChecked = true;
            mRarityTip = Learning::first(Learning::RARITY);
            mFoilTip = mFoilReward && Learning::first(Learning::FOIL);
        }
        else if (boosterDisplay && btn != JGE_BTN_NONE && (mRarityTip || mFoilTip))
        {
            mRarityTip = mFoilTip = false;
            if (btn == JGE_BTN_OK) return;
        }
#endif
        if (Learning::leads() && !Learning::has(Learning::PACK_OPENED) && btn != JGE_BTN_NONE && btn != JGE_BTN_SEC)
        {
            if (btn == JGE_BTN_OK)
                openGift();
            return;
        }
        if (btn == JGE_BTN_MENU)
        {
            if (boosterDisplay)
            {
                deleteDisplay();
                return;
            }
            MenuSound::play(MenuSound::CHOOSE);
            mStage = STAGE_SHOP_MENU;
            return;
        }
        else if (btn == JGE_BTN_CTRL)
            beginFilters();
        else if (boosterDisplay)
        {
            if (btn == JGE_BTN_SEC)
            {
                MenuSound::play(MenuSound::BACK);
                deleteDisplay();
            }
            else
            {
                boosterDisplay->CheckUserInput(btn);
                boosterDisplay->Update(dt);
            }
            return;
        }
        else if (btn == JGE_BTN_PRI) // so we don't shuffle while we view our newly purchased booster display.
        {
            MenuSound::play(MenuSound::CARD);
            srcCards->Shuffle();
            load();
            mGrumble.asked();
            disablePurchase = false;
            clearInput = true;
            return;

        }
        else if (btn == JGE_BTN_CANCEL)
        {
            MenuSound::play(MenuSound::CARD);
            options[Options::DISABLECARDS].number = !options[Options::DISABLECARDS].number;
        }
        else if (btn == JGE_BTN_SEC)
        {
            disablePurchase = false;
            MenuSound::play(MenuSound::BACK);
            leave();
            return;
        }
        else if (shopMenu)
        {
#if defined (IOS) || defined (ANDROID)
            if ((cycleCardsButton->ButtonPressed() || showCardListButton->ButtonPressed() || shopMenuButton->ButtonPressed()))
#else 
            if ( (btn == JGE_BTN_OK) && (cycleCardsButton->ButtonPressed() || showCardListButton->ButtonPressed() || shopMenuButton->ButtonPressed()))
#endif
            {
                disablePurchase = true;
                return;
            }
            else 
#if defined (IOS) || defined (ANDROID)
                if (clearInput && (btn == JGE_BTN_OK))
                {
                    clearInput = false;
                    disablePurchase = false;
                    return;
                }
            else
#endif
                if (shopMenu->CheckUserInput(btn))
                    srcCards->Touch();
        }
        if (shopMenu)
            shopMenu->Update(dt);

        break;
    case STAGE_FADE_IN:
        mParent->DoAnimation(TRANSITION_FADE_IN);
        mStage = STAGE_SHOP_SHOP;
        break;
    }
}

//Back to the main menu, with what was bought
void GameStateShop::leave()
{
    mStage = STAGE_SHOP_SHOP;
    mParent->DoTransition(TRANSITION_FADE, GAME_STATE_MENU);
    save();
    GameStateMenu::refreshCredits();
}

void GameStateShop::deleteDisplay()
{
    vector<MTGCardInstance*>::iterator i;
    for (i = subBooster.begin(); i != subBooster.end(); i++)
    {
        if (!*i)
            continue;
        delete *i;
    }
    subBooster.clear();
    mFoilReward = NULL;
    mDreamFoils = 0;
#ifdef PSP
    mPackChecked = mRarityTip = mFoilTip = false;
#endif
    SAFE_DELETE(boosterDisplay);
    SAFE_DELETE(boosterOpening);
}

void GameStateShop::enableButtons()
{
    cycleCardsButton->setIsSelectionValid(true);
    showCardListButton->setIsSelectionValid(true);
    shopMenuButton->setIsSelectionValid(true);
}

void GameStateShop::renderButtons()
{
    cycleCardsButton->Render();
    showCardListButton->Render();
    shopMenuButton->Render();
}

//The picture of the pack on sale in this slot, where the big card is shown. False if there is nothing to show.
bool GameStateShop::renderPack(int slot)
{
    if (slot < 0 || slot >= BOOSTER_SLOTS) return false;
    const string name = mBooster[slot].getId();
    bool blank = false;
    if (mPackShown[slot] != name)
    {
        mPackShown[slot] = name;
        mPackPicture[slot] = BoosterOpening::pictureOf(name, false);
    }
    string file = mPackPicture[slot];
    if (file.empty())
    {
        file = "booster_blank.png";
        blank = true;
    }
    JQuadPtr picture = WResourceManager::Instance()->RetrieveTempQuad(file);
    if (!picture.get()) return false;
    float scale = std::min(178.0f / picture->mHeight, 150.0f / picture->mWidth);
    JQuad quad(picture->mTex, 0, 0, picture->mWidth, picture->mHeight);
    quad.SetHotSpot(picture->mWidth / 2, picture->mHeight / 2);
    const int * foil = BoosterOpening::foilOf(name);
    JRenderer * r = JRenderer::GetInstance();
    if (!options[Options::CLASSICPACKS].number)
    {
        int tint[3] = {255,255,255};
        if (blank)
            for (int i = 0; i < 3; ++i)
                tint[i] = std::min(255, foil[i] * 5 / 4 + 14);
        BoosterOpening::drawWrapper(picture.get(), 385, 135, picture->mWidth*scale,
                                    picture->mHeight*scale, tint, mPackTilt, 1);
        if (blank) renderPackLabel(picture->mWidth * scale, picture->mHeight * scale, name);
        return true;
    }
    quad.SetColor(SCREEN_COLOR(110, 0, 0, 0)); //its shadow on the table
    r->RenderQuad(&quad, 385 + 4, 135 + 5, 0, scale, scale);
    if (blank) //the empty wrapper is drawn in greys
        quad.SetColor(SCREEN_COLOR(255, std::min(255, foil[0] * 5 / 4 + 14), std::min(255, foil[1] * 5 / 4 + 14), std::min(255, foil[2] * 5 / 4 + 14)));
    else
        quad.SetColor(SCREEN_COLOR(255, 255, 255, 255));
    r->RenderQuad(&quad, 385, 135, 0, scale, scale);
    if (blank) renderPackLabel(picture->mWidth * scale, picture->mHeight * scale, name);
    return true;
}

void GameStateShop::renderPackLabel(float width, float height, const string& name)
{
    BoosterOpening::drawLabel(name, NULL, 385, 135 - height / 2 + height * 0.06f, width, height / BoosterOpening::kHeight, 255);
}

void GameStateShop::Render()
{
    //Erase
    WFont * mFont = WResourceManager::Instance()->GetWFont(Fonts::MAIN_FONT);
    JRenderer * r = JRenderer::GetInstance();
    r->ClearScreen(ARGB(0,0,0,0));
    if (mStage == STAGE_FADE_IN)
        return;

#if defined (PSP)
    JQuadPtr mBg = WResourceManager::Instance()->RetrieveTempQuad("pspshop.jpg", TEXTURE_SUB_5551);
    if (mBg.get())
        r->RenderQuad(mBg.get(), 0, 0, 0, SCREEN_WIDTH_F / mBg->mWidth, SCREEN_HEIGHT_F / mBg->mHeight);

    JQuadPtr quad = WResourceManager::Instance()->RetrieveTempQuad("pspshop_light.jpg", TEXTURE_SUB_5551);
#else
    JQuadPtr mBg = WResourceManager::Instance()->RetrieveTempQuad("shop.jpg", TEXTURE_SUB_5551);
    if (mBg.get())
        r->RenderQuad(mBg.get(), 0, 0, 0, SCREEN_WIDTH_F / mBg->mWidth, SCREEN_HEIGHT_F / mBg->mHeight);

    JQuadPtr quad = WResourceManager::Instance()->RetrieveTempQuad("shop_light.jpg", TEXTURE_SUB_5551);
#endif


    if (boosterOpening && !menu)
    {
        boosterOpening->Render();
        return;
    }

    if (quad.get())
    {
        r->EnableTextureFilter(false);
        r->SetTexBlend(BLEND_SRC_ALPHA, BLEND_ONE);
        quad->SetColor(ARGB(lightAlpha,255,255,255));
        quad->SetHotSpot(0,quad->mHeight);
        r->RenderQuad(quad.get(), 0, SCREEN_HEIGHT, 0, 255.f / quad->mWidth, 272.f / quad->mHeight);
        r->SetTexBlend(BLEND_SRC_ALPHA, BLEND_ONE_MINUS_SRC_ALPHA);
        r->EnableTextureFilter(true);
    }

    if (shopMenu)
        shopMenu->Render();
    
    if (filterMenu && !filterMenu->isFinished())
        filterMenu->Render();
    else
    {
        if (boosterDisplay)
        {
            boosterDisplay->Render(true);
#ifdef PSP
            if (mRarityTip || mFoilTip)
            {
                // Use the rules panel, leaving the card, the pack and its controls visible.
                r->FillRect(226,11,229,171,SCREEN_COLOR(255,15,13,16));
                if (mRarityTip)
                    Learning::note(228,mFoilTip ? 14 : 44,225,"Rarity","Most cards are common.","Uncommons, rares and mythics","appear less often in packs.");
                if (mFoilTip) Learning::foil(228,mRarityTip ? 98 : 44,225);
                if (!(mRarityTip && mFoilTip))
                    SimpleMenu::RenderButtonHint(JGE_BTN_OK,_("Card details"),273,143);
            }
#endif
            if (mFoilReward || mDreamFoils)
            {
                mFont->SetColor(ARGB(255, 242, 208, 122));
                char foilsUnlocked[64];
                snprintf(foilsUnlocked, sizeof(foilsUnlocked), _("%i foils unlocked").c_str(), mDreamFoils);
                const string reward = mDreamFoils ? foilsUnlocked : _("Foil unlocked") + "  " + mFoilReward->data->getName();
                r->FillRect(228, 183, 225, 17, ARGB(235, 23, 17, 11));
                const float width = mFont->GetStringWidth(reward.c_str());
                const float scale = mFont->GetScale();
                if (width > 217) mFont->SetScale(scale * 217 / width);
                mFont->DrawString(reward.c_str(), 340, 184, JGETEXT_CENTER);
                mFont->SetScale(scale);
            }
        }
        else if (bigDisplay)
        {
            if (bigDisplay->mOffset.getPos() >= 0)
                bigDisplay->setSource(srcCards);
            else
                bigDisplay->setSource(NULL);
            //on a pack, the pack itself is shown; the back of a card only if it has no picture at all
            if (bigDisplay->mOffset.getPos() >= 0 || !renderPack(bigDisplay->mOffset.getPos() + BOOSTER_SLOTS))
                bigDisplay->Render();
        }
    }

    if (!menu && !boosterDisplay && (!filterMenu || filterMenu->isFinished())) mGrumble.render();

    //Render the info bar
    r->FillRect(0, SCREEN_HEIGHT - 17, SCREEN_WIDTH, 17, ARGB(128,0,0,0));
    std::ostringstream stream;
    stream << kCreditsString << playerdata->credits;
    mFont->SetColor(ARGB(255,255,255,255));
    mFont->DrawString(stream.str(), 5, SCREEN_HEIGHT - 14);

#ifndef TOUCH_ENABLED
    float len = 4 + mFont->GetStringWidth(kOtherCardsString.c_str());
    ButtonHints::draw(JGE_BTN_PRI, SCREEN_WIDTH - len - 10.5f, SCREEN_HEIGHT - 8, kPspIconScaleFactor);
    mFont->DrawString(kOtherCardsString, SCREEN_WIDTH - len, SCREEN_HEIGHT - 14);
    const float backX = 5 + mFont->GetStringWidth(stream.str().c_str()) + 22;
    ButtonHints::draw(JGE_BTN_SEC, backX, SCREEN_HEIGHT - 8, kPspIconScaleFactor);
    mFont->DrawString((string(": ") + _("Back")).c_str(), backX + 6.5f, SCREEN_HEIGHT - 14);
#else
    enableButtons();
#endif
    
    mFont->SetColor(ARGB(255,255,255,0));
    mFont->DrawString(descPurchase(bigSync.getPos()).c_str(), SCREEN_WIDTH / 2, SCREEN_HEIGHT - 14, JGETEXT_CENTER);
    mFont->SetColor(ARGB(255,255,255,255));

    if (menu)
        menu->Render();
    if (boosterDisplay) //below the name and the cost of the card
        mTip.render(240, 130, 200);
    else
        mTip.render(24, 14, 200);
    
    if ((!filterMenu || (filterMenu && filterMenu->isFinished()))&&!boosterDisplay)
        renderButtons();
    if (mStage == STAGE_ASK_ABOUT && options.keypadActive()) //what to search for in a filter
        options.keypadRender();
}

void GameStateShop::ButtonPressed(int controllerId, int controlId)
{
    int sel = bigSync.getOffset();
    switch (controllerId)
    {
    case -102: //Buying something...
        mStage = STAGE_SHOP_PURCHASE;
        if (menu)
            menu->Close();
        mBuying = controlId;
        return;
    case -145:
        if (controlId == -1)
        { //Nope, don't buy.
            if (sel < BOOSTER_SLOTS)
                cancelBooster(sel);
            else
                cancelCard(sel);
            menu->Close();
            mStage = STAGE_SHOP_SHOP;
            return;
        }
        if (sel > -1 && sel < SHOP_ITEMS)
        {
            if (controlId == -2)
            {
                playerdata->credits += mPrices[sel]; //We stole it.
                GameApp::mycredits = playerdata->credits;
            }
            if (sel < BOOSTER_SLOTS) //Clicked a booster.
                purchaseBooster(sel);
            else
                purchaseCard(sel);

            //Check if we just scored an award...
            if (myCollection && myCollection->totalPrice() > 10000)
            {
                GameOptionAward * goa = dynamic_cast<GameOptionAward *> (&options[Options::AWARD_COLLECTOR]);
                if (goa) goa->giveAward();
            }
        }
        mStage = STAGE_SHOP_SHOP;
        return;
    }
    //Basic Menu.
    switch (controlId)
    {
    case 12:
        leave();
        break;
    case 22:
        beginFilters();
        break;
    case -2:
        {
        playerdata->credits += 2000;
        GameApp::mycredits = playerdata->credits;
        }
    default:
        mStage = STAGE_SHOP_SHOP;
    }
    menu->Close();
}

void GameStateShop::OnScroll(int inXVelocity, int)
{
    // we ignore magnitude since there isn't any scrolling in the shop
    if (abs(inXVelocity) > 200)
    {
        bool flickRight = (inXVelocity >= 0);
        if (flickRight)
            mEngine->HoldKey_NoRepeat(JGE_BTN_PRI);
    }
}

//ShopBooster
ShopBooster::ShopBooster()
{
    pack = NULL;
    mainSet = NULL;
    altSet = NULL;
    mDream = false;
}
void ShopBooster::makeDream()
{
    mainSet = altSet = NULL;
    pack = NULL;
    mDream = true;
}
string ShopBooster::getSort()
{
    if (pack)
        return pack->getSort();
    return "";
}
;
string ShopBooster::getId()
{
    if (mDream)
        return "Dream Pack (15 foils)";
    if (!mainSet && pack)
        return pack->getName();
    if (!mainSet)
        return "";
    if (altSet && altSet != mainSet)
        return mainSet->id + " & " + altSet->id + " (15 Cards)";
    return mainSet->id + " Booster (15 Cards)";
}
string ShopBooster::getName()
{
    char buffer[512];
    if (mDream)
        return _("Dream Pack (15 foils)");
    if (!mainSet && pack)
        return pack->getName();
    if (altSet == mainSet)
        altSet = NULL;
    if (altSet)
        sprintf(buffer, _("%s & %s (15 Cards)").c_str(), mainSet->id.c_str(), altSet->id.c_str());
    else if (mainSet)
        sprintf(buffer, _("%s Booster (15 Cards)").c_str(), mainSet->id.c_str());
    return buffer;
}

void ShopBooster::randomize(MTGPacks * packlist)
{
    mDream = false;
    mainSet = NULL;
    altSet = NULL;
    pack = NULL;
    if (!setlist.size())
        return;
    if (packlist && setlist.size() > 10)
    { //FIXME make these an unlockable item.
        int rnd = rand() % 100;
        if (rnd <= Constants::CHANCE_CUSTOM_PACK)
        {
            randomCustom(packlist);
            return;
        }
    }
    randomStandard();
}
int ShopBooster::basePrice()
{
    if (mDream)
        return kDreamPrice;
    if (pack)
        return pack->getPrice();
    else if (altSet)
        return Constants::PRICE_MIXED_BOOSTER;
    return Constants::PRICE_BOOSTER;
}
void ShopBooster::randomCustom(MTGPacks * packlist)
{
    pack = packlist->randomPack();
    if (pack && !pack->isUnlocked())
        pack = NULL;
    if (!pack)
        randomStandard();
}
void ShopBooster::randomStandard()
{

    MTGSetInfo * si = setlist.randomSet(-1);
    mainSet = si;
    altSet = NULL;

    int mSetCount = si->counts[MTGSetInfo::TOTAL_CARDS];
    if (mSetCount < 80)
    {
        if (rand() % 100 < Constants::CHANCE_PURE_OVERRIDE)
        { //Chance of picking a pure pack instead.
            si = setlist.randomSet(-1, 80);
            mSetCount = si->counts[MTGSetInfo::TOTAL_CARDS];
            mainSet = si;
        }
        else
            altSet = setlist.randomSet(si->block, 80 - mSetCount);
    }
    else if (rand() % 100 < Constants::CHANCE_MIXED_OVERRIDE) //Chance of having a mixed booster anyways.
        altSet = setlist.randomSet(si->block);

    for (int attempts = 0; attempts < 10; attempts++)
    { //Try to prevent altSet == mainSet.
        if (altSet != mainSet)
            break;
        altSet = setlist.randomSet(-1, 80 - mSetCount);
    }
    if (altSet == mainSet)
        altSet = NULL; //Prevent "10E & 10E Booster"
    if (!altSet)
        pack = mainSet->mPack;

}
int ShopBooster::maxInventory()
{
    if (altSet || pack)
        return 2;
    return 5;
}
void ShopBooster::addToDeck(MTGDeck * d, WSrcCards *)
{
    if (!pack)
    { //A combination booster.
        MTGPack * mP = MTGPacks::getDefault();
        if (!altSet && mainSet->mPack)
            mP = mainSet->mPack;
        char buf[512];
        if (!altSet)
            sprintf(buf, "set:%s;", mainSet->id.c_str());
        else
            sprintf(buf, "set:%s;|set:%s;", mainSet->id.c_str(), altSet->id.c_str());
        mP->pool = buf;
        mP->assemblePack(d); //Use the primary packfile. assemblePack deletes pool.
    }
    else
        pack->assemblePack(d);
}

#ifdef TESTSUITE
bool ShopBooster::unitTest()
{
    //this tests the default random pack creation.
    MTGDeck * d = NEW MTGDeck(MTGCollection());
    char result[1024];

    randomStandard();
    MTGPack * mP = MTGPacks::getDefault();
    if(!altSet && mainSet->mPack) mP = mainSet->mPack;
    char buf[512];
    if(!altSet) sprintf(buf,"set:%s;",mainSet->id.c_str());
    else sprintf(buf,"set:%s;|set:%s;",mainSet->id.c_str(),altSet->id.c_str());
    mP->pool = buf;
    mP->assemblePack(d); //Use the primary packfile. assemblePack deletes pool.
    DeckDataWrapper* ddw = NEW DeckDataWrapper(d);
    bool res = true;

    int u = 0, r = 0, s = 0;
    int card = 0;
    for(int i=0;i<ddw->Size(true);i++)
    {
        MTGCard * c = ddw->getCard(i);
        if(!c) break;
        if(c->getRarity() == Constants::RARITY_R || c->getRarity() == Constants::RARITY_M)
        r+=ddw->count(c);
        else if(c->getRarity() == Constants::RARITY_U)
        u+=ddw->count(c);
        else if(c->getRarity() == Constants::RARITY_S)
        s+=ddw->count(c);
        card++;
    }
    int count = ddw->getCount();
    SAFE_DELETE(ddw);
    SAFE_DELETE(d);
    //Note: When there are special cards, the count IS going to be messed up, so do not perform the check for Rare and Uncommon in that case
    //also see http://code.google.com/p/wagic/issues/detail?id=644
    if(!s && (r != 1 || u != 3) ) 
    {
        sprintf(result, "<span class=\"error\">==Unexpected rarity count==</span><br />");
        TestSuite::Log(result);
        res = false;
    }
    if(count < 14)
    {
        sprintf(result, "<span class=\"error\">==Unexpected card count==</span><br />");
        TestSuite::Log(result);
        res = false;
    }
    sprintf(result, "<span class=\"success\">==Test Successful !==</span><br />");
    TestSuite::Log(result);
    SAFE_DELETE(ddw);
    SAFE_DELETE(d);
    return res;
}
#endif
