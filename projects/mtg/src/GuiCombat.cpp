#include "PrecompiledHeader.h"

#include "GameApp.h"
#include "GuiCombat.h"
#include "AIPlayer.h"
#include "GameObserver.h"
#include "SimpleMenu.h"
#include "Translate.h"
#include "Trash.h"

namespace
{
    const float kBlockersY = 84;
    const float kBlockerZoom = 2.0f;
    const float kAttackerX = 54;
    const float kAttackerY = 203;
    const float kAttackerZoom = 1.8f;
    const float kColumnWidth = 84;
    const float kSafeTime = 0.4f; //a button that was meant for something else must not close the screen
    const float kDoneX = SCREEN_WIDTH_F - 88;
    const float kHintsY = SCREEN_HEIGHT_F - 17;

    const PIXEL_TYPE kWhite = SCREEN_COLOR(255, 255, 255, 255);
    const PIXEL_TYPE kGrey = SCREEN_COLOR(255, 170, 170, 170);
    const PIXEL_TYPE kRed = SCREEN_COLOR(255, 255, 76, 48);
    const PIXEL_TYPE kGold = SCREEN_COLOR(255, 255, 205, 96);

    void drawText(const string& text, float x, float y, PIXEL_TYPE color, float scale = 1, int align = JGETEXT_CENTER)
    {
        WFont * font = WResourceManager::Instance()->GetWFont(Fonts::MAIN_FONT);
        font->SetScale(scale);
        font->SetColor(color);
        font->DrawString(text.c_str(), x, y, align);
        font->SetScale(DEFAULT_MAIN_FONT_SCALE);
    }

    string format(const string& text, int value)
    {
        char buffer[128];
        snprintf(buffer, sizeof(buffer), text.c_str(), value);
        return buffer;
    }

    //One square for each point, the first ones filled. Many points become a plain bar.
    void drawPoints(float x, float y, int filled, int total, PIXEL_TYPE color, bool isCentered = true)
    {
        JRenderer * r = JRenderer::GetInstance();
        const PIXEL_TYPE empty = SCREEN_COLOR(255, 62, 62, 70);
        if (total <= 0)
            return;
        if (total > 10)
        {
            const float width = 70;
            const float left = isCentered ? x - width / 2 : x;
            r->FillRect(left, y, width, 6, empty);
            r->FillRect(left, y, width * MIN(filled, total) / total, 6, color);
            return;
        }
        const float size = total > 7 ? 5.0f : 7.0f;
        const float left = isCentered ? x - (total * (size + 2) - 2) / 2 : x;
        for (int i = 0; i < total; ++i)
            r->FillRect(left + i * (size + 2), y, size, 6, i < filled ? color : empty);
    }

    void drawArrow(float x, float y, float size, PIXEL_TYPE color)
    {
        float xs[3] = { x - fabsf(size), x + fabsf(size), x };
        float ys[3] = { y, y, y + size };
        JRenderer::GetInstance()->FillPolygon(xs, ys, 3, color);
    }
}

GuiCombat::GuiCombat(GameObserver* go) :
    GuiLayer(go), activeAtk(NULL), mSelected(0), mIsOpen(false), mOpenTime(0), step(DAMAGE)
{
}

GuiCombat::~GuiCombat()
{
    for (inner_iterator it = attackers.begin(); it != attackers.end(); ++it)
        delete (*it);
}

void GuiCombat::Update(float dt)
{
    if (!mIsOpen || !activeAtk)
        return;
    mOpenTime += dt;
    activeAtk->Update(dt);
    for (vector<DefenserDamaged*>::iterator q = activeAtk->blockers.begin(); q != activeAtk->blockers.end(); ++q)
        (*q)->Update(dt);
}

void GuiCombat::validateDamage()
{
    switch (step)
    {
    case FIRST_STRIKE:
        observer->nextCombatStep();
        break;
    case DAMAGE:
        observer->userRequestNextGamePhase(false, false);
        break;
    default:
        cout << "COMBAT : Cannot validate damage in this phase" << endl;
        break;
    }
}

void GuiCombat::autoaffectDamage(AttackerDamaged* attacker, CombatStep step)
{
    attacker->clearDamage();
    unsigned damage = attacker->card->stepPower(step);
    for (vector<DefenserDamaged*>::iterator it = attacker->blockers.begin(); it != attacker->blockers.end(); ++it)
    {
        (*it)->clearDamage();
        unsigned actual_damage = MIN(damage, (unsigned)MAX((*it)->card->toughness, 0));
        if ((attacker->card->has(Constants::DEATHTOUCH) || attacker->card->has(Constants::PERPETUALDEATHTOUCH)) && actual_damage > 1)
            actual_damage = 1;
        (*it)->addDamage(actual_damage, attacker);
        attacker->addDamage((*it)->card->stepPower(step), *it);
        damage -= actual_damage;
    }
    if (damage > 0 && attacker->blockers.size() > 0 && !attacker->card->has(Constants::TRAMPLE))
        attacker->blockers[0]->addDamage(damage, attacker);
}

bool GuiCombat::isDeathtouch(AttackerDamaged* attacker)
{
    return attacker->card->has(Constants::DEATHTOUCH) || attacker->card->has(Constants::PERPETUALDEATHTOUCH);
}

int GuiCombat::getLethalDamage(AttackerDamaged* attacker, DefenserDamaged* blocker)
{
    return isDeathtouch(attacker) ? 1 : MAX(1, blocker->card->life);
}

//What is left goes to the opponent if the attacker has trample
int GuiCombat::getDamageLeft(AttackerDamaged* attacker)
{
    int damage = attacker->card->stepPower(step);
    for (size_t i = 0; i < attacker->blockers.size(); ++i)
        damage -= attacker->blockers[i]->sumDamages();
    return MAX(0, damage);
}

bool GuiCombat::isEverybodyDead(AttackerDamaged* attacker)
{
    for (size_t i = 0; i < attacker->blockers.size(); ++i)
        if (attacker->blockers[i]->sumDamages() < getLethalDamage(attacker, attacker->blockers[i]))
            return false;
    return true;
}

//Kills as many blockers as possible
void GuiCombat::suggestDamage(AttackerDamaged* attacker)
{
    vector<DefenserDamaged*> alive = attacker->blockers;
    for (size_t i = 0; i < alive.size(); ++i)
        alive[i]->clearDamage();

    int damage = attacker->card->stepPower(step);
    while (alive.size())
    {
        size_t weakest = 0;
        for (size_t i = 1; i < alive.size(); ++i)
            if (getLethalDamage(attacker, alive[i]) < getLethalDamage(attacker, alive[weakest]))
                weakest = i;
        const int lethal = getLethalDamage(attacker, alive[weakest]);
        if (lethal > damage)
            break;
        alive[weakest]->addDamage(lethal, attacker);
        damage -= lethal;
        alive.erase(alive.begin() + weakest);
    }
    for (size_t i = 0; i < alive.size(); ++i)
        giveUpToLethal(attacker, alive[i]);
    finishDamage(attacker);
}

//Nothing can be left over. The blockers that the player didn't touch are the last ones to get it,
//but with trample all of them need lethal damage before the opponent is hit.
void GuiCombat::finishDamage(AttackerDamaged* attacker)
{
    const vector<DefenserDamaged*>& blockers = attacker->blockers;
    const bool hasTrample = attacker->card->has(Constants::TRAMPLE) != 0;
    DefenserDamaged* mostHit = NULL;
    for (size_t i = 0; i < blockers.size(); ++i)
    {
        if (blockers[i]->sumDamages() <= 0)
            continue;
        giveUpToLethal(attacker, blockers[i]);
        if (!mostHit || blockers[i]->sumDamages() > mostHit->sumDamages())
            mostHit = blockers[i];
    }
    if (mostHit && !hasTrample)
    {
        mostHit->addDamage(getDamageLeft(attacker), attacker);
        return;
    }
    for (size_t i = 0; i < blockers.size(); ++i)
        giveUpToLethal(attacker, blockers[i]);
    if (blockers.size() && !hasTrample)
        blockers[0]->addDamage(getDamageLeft(attacker), attacker);
}

void GuiCombat::giveUpToLethal(AttackerDamaged* attacker, DefenserDamaged* blocker)
{
    const int missing = getLethalDamage(attacker, blocker) - blocker->sumDamages();
    if (missing > 0)
        blocker->addDamage(MIN(missing, getDamageLeft(attacker)), attacker);
}

//Moves one point of damage to this blocker, from where it is needed the least
bool GuiCombat::takeOne(DefenserDamaged* receiver)
{
    if (getDamageLeft(activeAtk) <= 0)
    {
        DefenserDamaged* giver = NULL;
        int best = 0;
        for (size_t i = 0; i < activeAtk->blockers.size(); ++i)
        {
            DefenserDamaged* blocker = activeAtk->blockers[i];
            const int damage = blocker->sumDamages();
            if (blocker == receiver || damage <= 0)
                continue;
            const int lethal = getLethalDamage(activeAtk, blocker);
            const int priority = damage > lethal ? 3 : damage < lethal ? 2 : 1;
            if (priority >= best)
            {
                best = priority;
                giver = blocker;
            }
        }
        if (!giver)
            return false;
        giver->addDamage(-1, activeAtk);
    }
    receiver->addDamage(1, activeAtk);
    return true;
}

void GuiCombat::toggleKill(DefenserDamaged* blocker)
{
    const int lethal = getLethalDamage(activeAtk, blocker);
    if (blocker->sumDamages() >= lethal)
    {
        blocker->clearDamage();
        return;
    }
    while (blocker->sumDamages() < lethal && takeOne(blocker))
        ;
}

//The next one that needs a decision of the player, in this direction
AttackerDamaged* GuiCombat::getShown(AttackerDamaged* from, int direction)
{
    int index = direction > 0 ? 0 : (int) attackers.size() - 1;
    for (size_t i = 0; from && i < attackers.size(); ++i)
        if (attackers[i] == from)
            index = (int) i + direction;
    for (; index >= 0 && index < (int) attackers.size(); index += direction)
        if (attackers[index]->show)
            return attackers[index];
    return NULL;
}

void GuiCombat::open(AttackerDamaged* attacker)
{
    activeAtk = attacker;
    mSelected = 0;
    mIsOpen = true;
    mOpenTime = 0;

    attacker->x = kAttackerX;
    attacker->y = kAttackerY;
    attacker->zoom = kAttackerZoom;
    attacker->t = 0;

    const size_t columns = attacker->blockers.size() + (attacker->card->has(Constants::TRAMPLE) ? 1 : 0);
    const float space = MIN(kColumnWidth, (SCREEN_WIDTH_F - 20) / columns);
    for (size_t i = 0; i < attacker->blockers.size(); ++i)
    {
        DefenserDamaged* blocker = attacker->blockers[i];
        if (blocker->card->view) //comes from its place on the battlefield
        {
            blocker->actX = blocker->card->view->actX;
            blocker->actY = blocker->card->view->actY;
        }
        blocker->x = SCREEN_WIDTH_F / 2 + (i - (columns - 1) / 2.0f) * space;
        blocker->y = kBlockersY;
        blocker->zoom = MIN(kBlockerZoom, space / 36);
        blocker->t = 0;
    }
}

void GuiCombat::close()
{
    activeAtk = NULL;
    mIsOpen = false;
}

void GuiCombat::confirm()
{
    finishDamage(activeAtk);
    if (AttackerDamaged* next = getShown(activeAtk, 1))
        open(next);
    else
        clickOK();
}

//The damage of all the blockers, for the log of actions
string GuiCombat::getDivision()
{
    std::ostringstream division;
    if (FIRST_STRIKE == step || DAMAGE == step)
        for (size_t i = 0; i < attackers.size(); ++i)
            for (size_t j = 0; j < attackers[i]->blockers.size(); ++j)
                division << " " << attackers[i]->blockers[j]->sumDamages();
    return division.str();
}

//Undo plays the log of actions again
void GuiCombat::replay(const string& division)
{
    if (step != ORDER && step != FIRST_STRIKE && step != DAMAGE)
        return; //the two copies of the duel differ: nothing to divide here
    std::istringstream numbers(division);
    for (size_t i = 0; i < attackers.size(); ++i)
        for (size_t j = 0; j < attackers[i]->blockers.size(); ++j)
        {
            int damage;
            if (!(numbers >> damage))
                break;
            attackers[i]->blockers[j]->clearDamage();
            attackers[i]->blockers[j]->addDamage(damage, attackers[i]);
        }
    clickOK();
}

bool GuiCombat::clickOK()
{
    observer->logAction(observer->currentlyActing(), "combatok" + getDivision());
    close();
    switch (step)
    {
    case BLOCKERS:
    case TRIGGERS:
        assert(false);//this is an assert for "do i show the screen that lets you select multiple blocker damage assignment.
        return false; // that should not happen

    case ORDER:
        observer->userRequestNextGamePhase(true, false);
        return true;
    case FIRST_STRIKE:
    case DAMAGE:
        validateDamage();
        return true;
    case END_FIRST_STRIKE:
        return false;
    case END_DAMAGE:
        JGE::GetInstance()->SendCommand("combatGuiEndDamage");
        return false; // nothing;
    }
    return false;
}

bool GuiCombat::clickOn(int x, int y)
{
    if (x >= kDoneX - 4 && y >= kHintsY - 6)
    {
        confirm();
        return true;
    }
    for (size_t i = 0; i < activeAtk->blockers.size(); ++i)
    {
        DefenserDamaged* blocker = activeAtk->blockers[i];
        if (fabsf(x - blocker->x) > 15 * blocker->zoom || fabsf(y - blocker->y) > 21 * blocker->zoom)
            continue;
        if (mSelected == i)
            toggleKill(blocker);
        mSelected = i;
        return true;
    }
    return false;
}

bool GuiCombat::CheckUserInput(JButton key)
{
    if (!mIsOpen || !activeAtk || JGE_BTN_MENU == key)
        return false;
    if (activeAtk->blockers.empty())
    {
        confirm();
        return true;
    }
    
    int x, y;
    if (JGE_BTN_NONE == key && observer->getInput()->GetLeftClickCoordinates(x, y))
    {
        clickOn(x, y);
        return true;
    }

    const size_t count = activeAtk->blockers.size();
    mSelected = MIN(mSelected, count - 1);
    DefenserDamaged* blocker = activeAtk->blockers[mSelected];
    switch (key)
    {
    case JGE_BTN_LEFT:
        mSelected = (mSelected + count - 1) % count;
        break;
    case JGE_BTN_RIGHT:
        mSelected = (mSelected + 1) % count;
        break;
    case JGE_BTN_UP:
        takeOne(blocker);
        break;
    case JGE_BTN_DOWN:
        if (blocker->sumDamages() > 0)
            blocker->addDamage(-1, activeAtk);
        break;
    case JGE_BTN_PRI:
        toggleKill(blocker);
        break;
    case JGE_BTN_CANCEL:
    case JGE_BTN_SEC:
        if (AttackerDamaged* previous = getShown(activeAtk, -1))
            open(previous);
        break;
    case JGE_BTN_OK:
        if (mOpenTime > kSafeTime)
            confirm();
        break;
    default:
        break;
    }
    return true;
}
            
void GuiCombat::renderBlocker(DefenserDamaged* blocker, bool isSelected)
{
    const int damage = blocker->sumDamages();
    const int lethal = getLethalDamage(activeAtk, blocker);
    const bool isDead = damage >= lethal;
    const float halfWidth = 15 * blocker->actZ;
    const float halfHeight = 21 * blocker->actZ;
            
    blocker->CardGui::Render();
    if (isSelected)
    {
        JRenderer * r = JRenderer::GetInstance();
        const float left = blocker->actX - halfWidth, top = blocker->actY - halfHeight;
        r->FillRect(left - 3, top - 3, 2 * halfWidth + 6, 3, kGold);
        r->FillRect(left - 3, top + 2 * halfHeight, 2 * halfWidth + 6, 3, kGold);
        r->FillRect(left - 3, top, 3, 2 * halfHeight, kGold);
        r->FillRect(left + 2 * halfWidth, top, 3, 2 * halfHeight, kGold);
        const float wave = 1.5f * sinf(mOpenTime * 6);
        drawArrow(blocker->actX, blocker->actY - halfHeight - 8 - wave, -6, kGold);
    }

    const float below = kBlockersY + 21 * kBlockerZoom;
    if (damage)
        drawText(format("-%i", damage), blocker->actX, blocker->actY - halfHeight * 0.75f, kRed, 2);
    drawPoints(blocker->actX, below + 7, damage, lethal, kRed);
    drawText(isDead ? (damage > lethal ? format(_("Dies (+%i)"), damage - lethal) : _("Dies")) : _("Survives"), blocker->actX, below + 17, isDead ? kRed : kGrey);
}

//With trample, what the blockers don't take
void GuiCombat::renderOpponent(float x)
{
    const int damage = getDamageLeft(activeAtk);
    const bool isPlayer = !activeAtk->card->isAttacking || activeAtk->card->isAttacking == observer->opponent();
    JQuadPtr picture = isPlayer ? observer->opponent()->getIcon() : WResourceManager::Instance()->RetrieveCard((MTGCardInstance*) activeAtk->card->isAttacking, CACHE_THUMB);
    const float width = 56;
    const float height = 80;
    if (picture.get())
    {
        JQuad quad(picture->mTex, picture->mX, picture->mY, picture->mWidth, picture->mHeight);
        JRenderer::GetInstance()->RenderQuad(&quad, x - width / 2, kBlockersY - height / 2, 0, width / quad.mWidth, height / quad.mHeight);
    }
    const bool isAllowed = isEverybodyDead(activeAtk);
    if (damage && isAllowed)
        drawText(format("-%i", damage), x, kBlockersY - 32, kRed, 2);
    drawText(isPlayer ? _("Opponent") : _("Planeswalker"), x, kBlockersY + height / 2 + 9, kWhite);
    if (damage && !isAllowed)
        drawText(_("Blockers first"), x, kBlockersY + height / 2 + 21, kGrey);
}

void GuiCombat::renderAttacker()
{
    MTGCardInstance * card = activeAtk->card;
    const int power = card->stepPower(step);
    const int left = getDamageLeft(activeAtk);
    const float textX = kAttackerX + 40;

    activeAtk->CardGui::Render();
    drawText(_(card->getName()), textX, kAttackerY - 34, kWhite, 1.35f, JGETEXT_LEFT);

    string status = format(_("%i damage to divide"), power);
    PIXEL_TYPE color = kWhite;
    if (left && card->has(Constants::TRAMPLE) && isEverybodyDead(activeAtk))
        status = format(_("%i damage tramples over"), left);
    else if (left)
    {
        status = format(_("%i damage left"), left);
        color = kGold;
    }
    drawText(status, textX, kAttackerY - 15, color, 1, JGETEXT_LEFT);
    drawPoints(textX, kAttackerY + 1, left, power, kGold, false);

    const int received = activeAtk->sumDamages();
    if (received)
        drawText(format(received >= card->life ? _("Receives %i: dies") : _("Receives %i: survives"), received), textX, kAttackerY + 13,
                 received >= card->life ? kRed : kGrey, 1, JGETEXT_LEFT);
}

void GuiCombat::Render()
{
    if (!mIsOpen || !activeAtk)
        return;
    JRenderer* r = JRenderer::GetInstance();
    r->FillRect(0, 0, SCREEN_WIDTH_F, SCREEN_HEIGHT_F, SCREEN_COLOR(225, 6, 7, 11));

    string title = FIRST_STRIKE == step ? _("First strike damage") : _("Combat damage");
    int count = 0, current = 0;
    for (AttackerDamaged* it = getShown(NULL, 1); it; it = getShown(it, 1))
    {
        ++count;
        if (it == activeAtk)
            current = count;
    }
    if (count > 1)
    {
        std::ostringstream position;
        position << title << " (" << current << "/" << count << ")";
        title = position.str();
    }
    drawText(title, SCREEN_WIDTH_F / 2, 5, kGold, 1.35f);

    for (size_t i = 0; i < activeAtk->blockers.size(); ++i)
        if (i != mSelected)
            renderBlocker(activeAtk->blockers[i], false);
    if (mSelected < activeAtk->blockers.size())
        renderBlocker(activeAtk->blockers[mSelected], true); //on top of its neighbours
    if (activeAtk->card->has(Constants::TRAMPLE))
    {
        const size_t columns = activeAtk->blockers.size() + 1;
        renderOpponent(SCREEN_WIDTH_F / 2 + (columns - 1) / 2.0f * MIN(kColumnWidth, (SCREEN_WIDTH_F - 20) / columns));
    }
    renderAttacker();

    r->FillRect(0, kHintsY - 6, SCREEN_WIDTH_F, 1, SCREEN_COLOR(255, 92, 84, 66));
    float x = SimpleMenu::RenderButtonHint(JGE_BTN_LEFT, "", 12, kHintsY);
    x = SimpleMenu::RenderButtonHint(JGE_BTN_RIGHT, _("Choose"), x, kHintsY);
    x = SimpleMenu::RenderButtonHint(JGE_BTN_UP, "", x, kHintsY);
    x = SimpleMenu::RenderButtonHint(JGE_BTN_DOWN, _("Damage"), x, kHintsY);
    DefenserDamaged* blocker = mSelected < activeAtk->blockers.size() ? activeAtk->blockers[mSelected] : NULL;
    const bool isDead = blocker && blocker->sumDamages() >= getLethalDamage(activeAtk, blocker);
    SimpleMenu::RenderButtonHint(JGE_BTN_PRI, isDead ? _("Spare") : _("Kill"), x, kHintsY);
    SimpleMenu::RenderButtonHint(JGE_BTN_OK, _("Done"), kDoneX, kHintsY);
}

int GuiCombat::resolve() // Returns the number of damage objects dealt this turn.
{
    DamageStack* stack = NEW DamageStack(observer);
    for (inner_iterator it = attackers.begin(); it != attackers.end(); ++it)
    {
        MTGCardInstance * attacker = (*it)->card;
        signed dmg = attacker->stepPower(step);
        for (vector<DefenserDamaged*>::iterator q = (*it)->blockers.begin(); q != (*it)->blockers.end(); ++q)
        {
            for (vector<Damage>::iterator d = (*q)->damages.begin(); d != (*q)->damages.end(); ++d)
                stack->Add(NEW Damage(*d));
            dmg -= (*q)->sumDamages();
        }

        if (dmg > 0 && ((!attacker->isBlocked()) || attacker->has(Constants::TRAMPLE)))
            stack->Add(NEW Damage(observer, (*it)->card, (Damageable*)attacker->isAttacking?(Damageable*)attacker->isAttacking:observer->opponent(), dmg, Damage::DAMAGE_COMBAT));

        for (vector<Damage>::iterator d = (*it)->damages.begin(); d != (*it)->damages.end(); ++d)
            stack->Add(NEW Damage(*d));
    }
    int v = stack->mObjects.size();
    if (v > 0)
    {
        observer->mLayers->stackLayer()->Add(stack);
        observer->mLayers->stackLayer()->resolve(); // This will delete the damage stack which will in turn delete the Damage it contains
    }
    else
        SAFE_DELETE(stack);
    return v;
}

int GuiCombat::receiveEventPlus(WEvent* e)
{
    if (WEventCreatureAttacker* event = dynamic_cast<WEventCreatureAttacker*>(e))
    {
        if (NULL == event->after)
            return 0;
        Pos pos(0, 0, 0, 0, 255);
        if (event->card->view != NULL)
            pos = *event->card->view;

        AttackerDamaged* t = NEW AttackerDamaged(event->card, pos, true, NULL);
        attackers.push_back(t);
        return 1;
    }
    else if (WEventCreatureBlocker* event = dynamic_cast<WEventCreatureBlocker*>(e))
    {
        for (inner_iterator it = attackers.begin(); it != attackers.end(); ++it)
            if ((*it)->card == event->after)
            {
                Pos pos(0, 0, 0, 0, 255);
                if (event->card->view != NULL)
                    pos = *event->card->view;

                DefenserDamaged* t = NEW DefenserDamaged(event->card, pos, true, NULL);
                (*it)->blockers.push_back(t);
                return 1;
            }
        return 0;
    }
    else if (WEventCreatureBlockerRank* event = dynamic_cast<WEventCreatureBlockerRank*>(e))
    {
        for (inner_iterator it = attackers.begin(); it != attackers.end(); ++it)
            if ((*it)->card == event->attacker)
            {
                vector<DefenserDamaged*>::iterator it1, it2;
                for (it1 = (*it)->blockers.begin(); it1 != (*it)->blockers.end(); ++it1)
                    if ((*it1)->card == event->card)
                        break;
                if ((*it)->blockers.end() == it1)
                    return 1;
                for (it2 = (*it)->blockers.begin(); it2 != (*it)->blockers.end(); ++it2)
                    if ((*it2)->card == event->exchangeWith)
                        break;
                if ((*it)->blockers.end() == it2)
                    return 1;
                std::iter_swap(it1, it2);
                autoaffectDamage(*it, DAMAGE);
            }
        return 1;
    }
    return 0;
}
int GuiCombat::receiveEventMinus(WEvent* e)
{
    if (WEventZoneChange* event = dynamic_cast<WEventZoneChange*>(e))
        if (observer->players[0]->game->inPlay == event->from || observer->players[1]->game->inPlay == event->from)
        {
            for (inner_iterator it = attackers.begin(); it != attackers.end(); ++it)
                if ((*it)->card == event->card->previous || (*it)->card == event->card)
                {
                    AttackerDamaged* d = *it;
                    if (activeAtk == *it)
                        close();
                    attackers.erase(it);
                    observer->mTrash->trash(d);
                    return 1;
                }
                else
                    for (vector<DefenserDamaged*>::iterator q = (*it)->blockers.begin(); q != (*it)->blockers.end(); ++q)
                        if ((*q)->card == event->card->previous || (*q)->card == event->card)
                        {
                            DefenserDamaged* d = *q;
                            (*it)->blockers.erase(q);
                            observer->mTrash->trash(d);
                            return 1;
                        }
            return 0;
        }
    if (WEventCreatureAttacker* event = dynamic_cast<WEventCreatureAttacker*>(e))
    {
        if (NULL == event->before)
            return 0;
        for (inner_iterator it = attackers.begin(); it != attackers.end(); ++it)
            if ((*it)->card == event->card)
            {
                AttackerDamaged* d = *it;
                if (activeAtk == d)
                    close();
                attackers.erase(it);
                observer->mTrash->trash(d);
                return 1;
            }
        return 0;
    }
    else if (WEventCreatureBlocker* event = dynamic_cast<WEventCreatureBlocker*>(e))
    {
        for (inner_iterator it = attackers.begin(); it != attackers.end(); ++it)
            if ((*it)->card == event->before)
                for (vector<DefenserDamaged*>::iterator q = (*it)->blockers.begin(); q != (*it)->blockers.end(); ++q)
                    if ((*q)->card == event->card)
                    {
                        DefenserDamaged* d = *q;
                        (*it)->blockers.erase(q);
                        observer->mTrash->trash(d);
                        return 1;
                    }
        return 0;
    }
    else if (WEventPhaseChange* event = dynamic_cast<WEventPhaseChange*>(e))
    {
        if (MTG_PHASE_COMBATDAMAGE == event->to->id)
            step = BLOCKERS;
        else
            close();
    }
    else if (WEventCombatStepChange* event = dynamic_cast<WEventCombatStepChange*>(e))
        switch (event->step)
        {
        case BLOCKERS:
            break;

        case TRIGGERS:
            step = TRIGGERS;
            return 1;

        case ORDER:
        {
            if (ORDER == step)
                return 0; // Why do I take this twice ? >.>
            if (!observer->currentPlayer->displayStack())
            {
                observer->nextCombatStep();
                return 1;
            }
            for (inner_iterator it = attackers.begin(); it != attackers.end(); ++it)
                autoaffectDamage(*it, DAMAGE);
            if (observer->currentPlayer->playMode == Player::MODE_TEST_SUITE)
            {
                for (inner_iterator it = attackers.begin(); it != attackers.end(); ++it)
                    if ((*it)->blockers.size() > 1)
                    {
                        step = ORDER; //the tests are written for the rules that had an order of blockers, they confirm it
                        return 1;
                    }
            }
            observer->userRequestNextGamePhase(false, false);
            return 1;
        }
        case FIRST_STRIKE:
            step = FIRST_STRIKE;
            for (inner_iterator attacker = attackers.begin(); attacker != attackers.end(); ++attacker)
                if ((*attacker)->card->has(Constants::FIRSTSTRIKE) || (*attacker)->card->has(Constants::DOUBLESTRIKE))
                    goto DAMAGE;
            observer->nextCombatStep();
            break;
        case END_FIRST_STRIKE:
            step = END_FIRST_STRIKE;
            {
                //If an attacker strikes first, the damage was already divided in the previous step
                bool isDivided = false;
                for (inner_iterator attacker = attackers.begin(); attacker != attackers.end(); ++attacker)
                    if ((*attacker)->card->has(Constants::FIRSTSTRIKE) || (*attacker)->card->has(Constants::DOUBLESTRIKE))
                        isDivided = true;
                for (inner_iterator attacker = attackers.begin(); !isDivided && attacker != attackers.end(); ++attacker)
                    autoaffectDamage(*attacker, FIRST_STRIKE);
            }
            if (0 == resolve())
                observer->nextCombatStep();
            //else go->mLayers->stackLayer()->AddNextGamePhase(); //uncomment to add "interrupt" offer after first strike, rather than giving priority to current player
            return 1;
        case DAMAGE:
            DAMAGE: step = event->step;
            if (!observer->currentPlayer->displayStack())
            {
                ((AIPlayer *) observer->currentPlayer)->affectCombatDamages(step);
                observer->userRequestNextGamePhase(false, false);
                return 1;
            }
            {
                const bool isTest = observer->currentPlayer->playMode == Player::MODE_TEST_SUITE;
                for (inner_iterator it = attackers.begin(); it != attackers.end(); ++it)
                {
                    AttackerDamaged* attacker = *it;
                    const bool strikesNow = attacker->card->has(Constants::DOUBLESTRIKE) || (attacker->card->has(Constants::FIRSTSTRIKE) ^ (DAMAGE == step));
                    const bool hasTrample = attacker->card->has(Constants::TRAMPLE) != 0;
                    autoaffectDamage(attacker, step);
                    if (isTest)
                        attacker->show = strikesNow && attacker->blockers.size() > (size_t) (hasTrample ? 0 : 1);
                    else
                    {
                        suggestDamage(attacker);
                        //There is nothing to choose if all of them die anyway
                        attacker->show = strikesNow && attacker->blockers.size() > 1 && attacker->card->stepPower(step) > 0 && !isEverybodyDead(attacker);
                    }
                }
                if (AttackerDamaged* first = getShown(NULL, 1))
                    open(first);
                else
                    observer->nextCombatStep();
            }
            return 1;
        case END_DAMAGE:
            step = END_DAMAGE;
            if (0 == resolve())
                observer->userRequestNextGamePhase(false, false);
            return 1;
        }
    return 0;
}
