#include "PrecompiledHeader.h"

#include "Damage.h"
#include "DuelLayers.h"
#include "GameObserver.h"
#include "GuiAvatars.h"
#include "GuiImpact.h"
#include "GuiStatic.h"
#include "MTGCardInstance.h"
#include "Translate.h"
#include "WFont.h"
#include "WResourceManager.h"

namespace
{
    const float kNumberLife = 1.2f;
    const float kFlashLife = 0.3f;
    const float kShakeLife = 0.45f;
    const float kHurtLife = 0.5f;
    const float kMergeTime = 0.12f; //attackers that hit at the same time add up to a single number
    const float kNumberWidth = 22;
    const float kCardWidth = 30;
    const float kCardHeight = 42;
    const int kBigDamage = 8; //in one turn; less than this looks as it always did
    const int kBigAgain = 5; //this much more in the same turn, and it is shown once more
    const float kSlamLife = 1.7f;

    float unit()
    {
        return (rand() % 1000) / 1000.0f;
    }

    //A line that gets thinner from one end to the other
    void taper(float x0, float y0, float x1, float y1, float w0, float w1, PIXEL_TYPE color)
    {
        const float dx = x1 - x0, dy = y1 - y0, length = sqrtf(dx * dx + dy * dy);
        if (length < 0.1f) return;
        const float nx = -dy / length / 2, ny = dx / length / 2;
        float xs[4] = { x0 + nx * w0, x1 + nx * w1, x1 - nx * w1, x0 - nx * w0 };
        float ys[4] = { y0 + ny * w0, y1 + ny * w1, y1 - ny * w1, y0 - ny * w0 };
        JRenderer::GetInstance()->FillPolygon(xs, ys, 4, color);
    }
}

GuiImpact::GuiImpact(DuelLayers * duelLayers) :
    GuiLayer(duelLayers), mHurt(0), mClock(0), mLastSoundTime(-1), mDealUntil(-1)
{
    mTurnNumber = -1;
    for (int i = 0; i < 2; ++i)
    {
        mTurns[i].damage = mTurns[i].shown = 0;
        mTurns[i].since = 0;
        mSlams[i].age = kSlamLife;
        mShakes[i].strength = 0;
        mShakes[i].age = kShakeLife;
    }
}

int GuiImpact::receiveEventPlus(WEvent * event)
{
    if (options[Options::DISABLEIMPACT].number || !observer->getResourceManager() || observer->isLoading())
        return 0;

    if (WEventLife * life = dynamic_cast<WEventLife*>(event))
    {
        if (life->amount)
            hitPlayer(life->player, life->amount, life->amount > 0 ? LIFE : DAMAGE);
    }
    else if (WEventplayerPoisoned * poison = dynamic_cast<WEventplayerPoisoned*>(event))
    {
        if (poison->nb_count > 0)
            hitPlayer(poison->player, poison->nb_count, POISON);
    }
    else if (WEventDamage * hit = dynamic_cast<WEventDamage*>(event))
    {
        //Players are already covered by the loss of life
        if (hit->damage->target && hit->damage->target->type_as_damageable == Damageable::DAMAGEABLE_MTGCARDINSTANCE && hit->damage->damage > 0)
            hitCard((MTGCardInstance *) hit->damage->target, hit->damage->damage);
    }
    else if (WEventZoneChange * move = dynamic_cast<WEventZoneChange*>(event))
    {
        MTGPlayerCards * zones = mpDuelLayers->getRenderedPlayer()->game;
        if (move->from == zones->library && move->to == zones->hand && mClock >= mDealUntil)
            playSound("card_draw.wav");
        if (move->card && move->card->isInPlay(observer) && move->from != move->to)
        {
            const string name = move->card->getName();
            if (name.find("Fblthp") != string::npos) mLost.start(SCREEN_HEIGHT_F - 24);
            else if (name == "Storm Crow") mFlock.start();
        }
    }
    else if (WEventplayerShuffled * shuffled = dynamic_cast<WEventplayerShuffled*>(event))
    {
        //A duel starts with the sound of a deck being shuffled (it was the sound of one card drawn); a mulligan
        //and every card that makes the player shuffle sound like it too
        if (shuffled->player == mpDuelLayers->getRenderedPlayer())
        {
            playSound("shuffle.wav");
            mDealUntil = mClock + 1.0f;
        }
    }
    return 0; //the other layers need these events too
}

void GuiImpact::hitPlayer(Player * player, int amount, Kind kind)
{
    const bool isSelf = player == mpDuelLayers->getRenderedPlayer();
    GuiAvatar * avatar = isSelf ? mpDuelLayers->GetAvatars()->GetSelf() : mpDuelLayers->GetAvatars()->GetOpponent();

    //The portraits are in opposite corners of the screen
    if (isSelf)
        addNumber(kind, player, amount, avatar->x - 20, avatar->y - 36, -1);
    else
        addNumber(kind, player, amount, avatar->x + 24, avatar->y + 24, 1);

    if (kind == LIFE)
    {
        playSound("life_gain.wav");
        return;
    }

    const float strength = MIN(8.0f, 2.5f + abs(amount) * 0.7f);
    Shake& shake = mShakes[isSelf ? 0 : 1];
    if (shake.age >= kMergeTime || shake.strength < strength)
        shake.strength = strength;
    shake.age = 0;
    if (isSelf)
        mHurt = 1;
    playSound("hit_player.wav");

    if (kind == DAMAGE)
    {
        if (mTurnNumber != observer->turn)
        {
            mTurnNumber = observer->turn;
            for (int i = 0; i < 2; ++i)
                mTurns[i].damage = mTurns[i].shown = 0;
        }
        Turn& turn = mTurns[isSelf ? 0 : 1];
        turn.damage += abs(amount);
        turn.since = 0;
    }
}

void GuiImpact::startSlam(int side)
{
    Turn& turn = mTurns[side];
    Slam& slam = mSlams[side];
    GuiAvatar * avatar = side ? mpDuelLayers->GetAvatars()->GetOpponent() : mpDuelLayers->GetAvatars()->GetSelf();
    turn.shown = turn.damage;
    slam.amount = turn.damage;
    slam.age = 0;
    slam.power = MIN(1.0f, 0.45f + (turn.damage - kBigDamage) / 20.0f);
    //the middle of the portrait
    slam.x = avatar->x + (side ? 15.f : -15.f);
    slam.y = avatar->y + (side ? 22.f : -22.f);
    mShakes[side].strength = 9 + 8 * slam.power;
    mShakes[side].age = 0;

    //the cracks go from the portrait into the screen, which is a quarter turn, and a little more
    const float first = side ? -0.2f : (float) M_PI - 0.2f, step = ((float) M_PI / 2 + 0.4f) / (CRACKS - 1);
    for (int i = 0; i < CRACKS; ++i)
    {
        float angle = first + (i + 0.5f * (unit() - 0.5f)) * step;
        const float length = (i % 2 ? 0.7f : 1.0f) * (0.75f + 0.5f * unit()) * (90 + 190 * slam.power) / (CRACK_POINTS - 1);
        float x = slam.x + 10 * cosf(angle), y = slam.y + 10 * sinf(angle);
        for (int j = 0; j < CRACK_POINTS; ++j)
        {
            slam.crackX[i][j] = x;
            slam.crackY[i][j] = y;
            const float bent = angle + (unit() - 0.5f) * 0.5f;
            x += length * (0.7f + 0.6f * unit()) * cosf(bent);
            y += length * (0.7f + 0.6f * unit()) * sinf(bent);
        }
    }
    for (int i = 0; i < SHARDS; ++i)
    {
        const float angle = first + unit() * ((float) M_PI / 2 + 0.4f), speed = 110 + 210 * unit() * (0.6f + slam.power);
        slam.shardX[i] = speed * cosf(angle);
        slam.shardY[i] = speed * sinf(angle);
    }
}

void GuiImpact::renderSlam(int side)
{
    const Slam& slam = mSlams[side];
    if (slam.age >= kSlamLife) return;
    JRenderer * r = JRenderer::GetInstance();
    const float t = slam.age, fade = MIN(1.0f, (kSlamLife - t) / 0.5f);

    //a blink of light over the whole screen: red when it hurts the player, gold when it is the player who hurts
    if (t < 0.22f)
        r->FillRect(0, 0, SCREEN_WIDTH_F, SCREEN_HEIGHT_F, SCREEN_COLOR((int) (120 * slam.power * (1 - t / 0.22f)), 255, side ? 214 : 60, side ? 130 : 40));

    //the cracks shoot out, stay a moment and fade
    const float reach = MIN(1.0f, t / 0.1f) * (CRACK_POINTS - 1);
    const int dark = (int) (215 * fade), light = (int) (190 * fade);
    for (int i = 0; i < CRACKS; ++i)
        for (int j = 0; j + 1 < CRACK_POINTS && j < reach; ++j)
        {
            const float part = MIN(1.0f, reach - j), thick = (2.2f + 2.6f * slam.power) * (CRACK_POINTS - 1 - j) / (CRACK_POINTS - 1), thin = MAX(0.4f, thick - 1);
            const float x0 = slam.crackX[i][j], y0 = slam.crackY[i][j];
            const float x1 = x0 + (slam.crackX[i][j + 1] - x0) * part, y1 = y0 + (slam.crackY[i][j + 1] - y0) * part;
            taper(x0 + 1, y0 + 1, x1 + 1, y1 + 1, thick + 1, thin + 0.8f, SCREEN_COLOR(dark, 24, 12, 10)); //the depth of the glass
            taper(x0, y0, x1, y1, thick, MAX(1.0f, thin), SCREEN_COLOR(light, 255, 250, 238)); //and the light on its edge
            //pieces break between one crack and the next
            if (j && j < 4 && i + 1 < CRACKS && (i * 3 + j * 5 + slam.amount) % 4 && part >= 1)
            {
                const float x2 = slam.crackX[i + 1][j], y2 = slam.crackY[i + 1][j];
                taper(x0 + 1, y0 + 1, x2 + 1, y2 + 1, 1.8f, 1.8f, SCREEN_COLOR(dark * 3 / 4, 24, 12, 10));
                taper(x0, y0, x2, y2, 1.1f, 1.1f, SCREEN_COLOR(light * 3 / 4, 255, 250, 238));
                if ((i + j) % 2)
                {
                    float xs[4] = { x0, slam.crackX[i][j - 1], slam.crackX[i + 1][j - 1], x2 }, ys[4] = { y0, slam.crackY[i][j - 1], slam.crackY[i + 1][j - 1], y2 };
                    r->FillPolygon(xs, ys, 4, SCREEN_COLOR(light / 5, 255, 250, 238));
                }
            }
        }

    //a wave
    const float wave = t / 0.5f;
    if (wave < 1)
    {
        const float radius = 20 + 260 * slam.power * (1 - (1 - wave) * (1 - wave)), width = 9 * (1 - wave) + 1;
        const int kSides = 30;
        for (int i = 0; i < kSides; ++i)
        {
            const float a = i * 2 * (float) M_PI / kSides, b = (i + 1) * 2 * (float) M_PI / kSides;
            taper(slam.x + radius * cosf(a), slam.y + radius * sinf(a), slam.x + radius * cosf(b), slam.y + radius * sinf(b), width, width,
                SCREEN_COLOR((int) (150 * (1 - wave)), 255, side ? 220 : 120, side ? 150 : 90));
        }
    }

    //splinters
    for (int i = 0; i < SHARDS && t < 1; ++i)
    {
        const float x = slam.x + slam.shardX[i] * t, y = slam.y + slam.shardY[i] * t + 190 * t * t, size = 2.5f + (i % 4), a = i + t * (6 + i % 5);
        float xs[3] = { x + size * cosf(a), x + size * cosf(a + 2), x + size * 0.7f * cosf(a + 4) };
        float ys[3] = { y + size * sinf(a), y + size * sinf(a + 2), y + size * 0.7f * sinf(a + 4) };
        r->FillPolygon(xs, ys, 3, SCREEN_COLOR((int) (230 * (1 - t)), 255, side ? 224 : 150, side ? 160 : 120));
    }

    //the sum of the turn falls on the table
    const float x = side ? 128.f : SCREEN_WIDTH_F - 128, y = side ? 84.f : SCREEN_HEIGHT_F - 92;
    const float drop = expf(-t * 15), shake = 3.5f * expf(-t * 7) * sinf(t * 70);
    const int alpha = (int) (255 * fade * MIN(1.0f, t / 0.05f));
    char text[24];
    snprintf(text, sizeof(text), "%i", slam.amount);
    WFont * big = WResourceManager::Instance()->GetWFont(Fonts::MENU_FONT);
    const float before = big->GetScale();
    big->SetScale((2.1f + 0.7f * slam.power) * (1 + 1.5f * drop));
    const float up = y - big->GetHeight() * big->GetScale() / 2;
    big->SetColor(SCREEN_COLOR(alpha * 3 / 4, 0, 0, 0));
    big->DrawString(text, x + shake + 2, up + 2, JGETEXT_CENTER);
    big->SetColor(side ? SCREEN_COLOR(alpha, 255, 206, 92) : SCREEN_COLOR(alpha, 255, 74, 44));
    big->DrawString(text, x + shake, up, JGETEXT_CENTER);
    big->SetScale(before);
    big->SetColor(SCREEN_COLOR(255, 255, 255, 255));
    if (t > 0.18f)
    {
        WFont * font = WResourceManager::Instance()->GetWFont(Fonts::MAIN_FONT);
        const string line = _("damage in one turn");
        font->SetScale(1);
        const float width = font->GetStringWidth(line.c_str()) + 14;
        r->FillRect(x - width / 2, y + 25, width, 15, SCREEN_COLOR(alpha * 3 / 5, 0, 0, 0));
        font->SetColor(SCREEN_COLOR(alpha, 255, 240, 214));
        font->DrawString(line.c_str(), x, y + 26, JGETEXT_CENTER);
    }
}

void GuiImpact::hitCard(MTGCardInstance * card, int amount)
{
    if (!card->view || !card->isInPlay(observer))
        return;

    const bool isSelf = card->controller() == mpDuelLayers->getRenderedPlayer();
    Pos * view = card->view;
    addNumber(DAMAGE, card, -amount, view->x, view->y - 8, isSelf ? 1.0f : -1.0f);

    const bool isTapped = fabsf(sinf(view->t)) > 0.7f;
    Flash flash = { view->x, view->y, (isTapped ? kCardHeight : kCardWidth) * view->zoom, (isTapped ? kCardWidth : kCardHeight) * view->zoom, 0 };
    mFlashes.push_back(flash);

    //The card is pushed away from the enemy, then comes back to its place
    view->actY += (isSelf ? 1 : -1) * MIN(12.0f, 4.0f + amount);
    view->actZ *= 1.12f;
    playSound("hit_creature.wav");
}

void GuiImpact::addNumber(Kind kind, const void * target, int amount, float x, float y, float direction)
{
    for (vector<Number>::iterator it = mNumbers.begin(); it != mNumbers.end(); ++it)
    {
        if (it->target != target)
            continue;
        if (it->kind == kind && it->age < kMergeTime)
        {
            it->amount += amount;
            return;
        }
        //Make room for the new one
        y = direction > 0 ? MIN(y, it->y - 13) : MAX(y, it->y + 13);
    }

    //Creatures that fight each other are almost on top of each other, but their numbers have to be readable
    //(at most a few steps aside: with a position far off the screen, adding the width changes nothing and this would never end)
    int steps = 0;
    for (size_t i = 0; i < mNumbers.size();)
    {
        if (steps < 8 && mNumbers[i].target != target && fabsf(mNumbers[i].x - x) < kNumberWidth && fabsf(mNumbers[i].y - y) < 14)
        {
            x = mNumbers[i].x + kNumberWidth;
            i = 0;
            ++steps;
        }
        else
            ++i;
    }

    Number number = { kind, target, amount, x, y, direction, 0 };
    mNumbers.push_back(number);
}

void GuiImpact::playSound(const string& name)
{
    if (name == mLastSound && mClock - mLastSoundTime < kMergeTime)
        return; //several things at once are a single sound
    mLastSound = name;
    mLastSoundTime = mClock;
    observer->getResourceManager()->PlaySample(name);
}

void GuiImpact::updateShake(Shake& shake, GuiAvatar * avatar, float dt)
{
    if (shake.age >= kShakeLife)
        return;
    shake.age += dt;
    const float strength = shake.strength * MAX(0.0f, 1 - shake.age / kShakeLife);
    avatar->actX = avatar->x + strength * sinf(shake.age * 75);
    avatar->actY = avatar->y + strength * 0.5f * sinf(shake.age * 58 + 1);
}

void GuiImpact::Update(float dt)
{
    mClock += dt;
    mLost.update(dt);
    mFlock.update(dt);
    mHurt = MAX(0.0f, mHurt - dt / kHurtLife);
    for (int i = 0; i < 2; ++i)
    {
        Turn& turn = mTurns[i];
        turn.since += dt;
        mSlams[i].age += MIN(dt, 0.05f); //a slow frame must not swallow it
        //several attackers hit one after the other: their sum is shown, once
        if (turn.since > kMergeTime && turn.damage >= kBigDamage && (!turn.shown || turn.damage >= turn.shown + kBigAgain))
            startSlam(i);
    }
    updateShake(mShakes[0], mpDuelLayers->GetAvatars()->GetSelf(), dt);
    updateShake(mShakes[1], mpDuelLayers->GetAvatars()->GetOpponent(), dt);

    for (size_t i = 0; i < mNumbers.size();)
    {
        Number& number = mNumbers[i];
        number.age += dt;
        number.y += number.direction * dt * 34 * MAX(0.0f, 1 - number.age / kNumberLife);
        if (number.age >= kNumberLife)
            mNumbers.erase(mNumbers.begin() + i);
        else
            ++i;
    }
    for (size_t i = 0; i < mFlashes.size();)
    {
        mFlashes[i].age += dt;
        if (mFlashes[i].age >= kFlashLife)
            mFlashes.erase(mFlashes.begin() + i);
        else
            ++i;
    }
}

void GuiImpact::Render()
{
    JRenderer * r = JRenderer::GetInstance();

    if (mHurt > 0)
    {
        const int kSteps = 7;
        const float kStep = 4;
        for (int i = 0; i < kSteps; ++i)
        {
            const PIXEL_TYPE red = SCREEN_COLOR((int) (110 * mHurt * mHurt * (kSteps - i) / kSteps), 220, 0, 0);
            const float border = i * kStep;
            r->FillRect(border, border, SCREEN_WIDTH_F - 2 * border, kStep, red);
            r->FillRect(border, SCREEN_HEIGHT_F - border - kStep, SCREEN_WIDTH_F - 2 * border, kStep, red);
            r->FillRect(border, border + kStep, kStep, SCREEN_HEIGHT_F - 2 * border - 2 * kStep, red);
            r->FillRect(SCREEN_WIDTH_F - border - kStep, border + kStep, kStep, SCREEN_HEIGHT_F - 2 * border - 2 * kStep, red);
        }
    }

    for (vector<Flash>::iterator it = mFlashes.begin(); it != mFlashes.end(); ++it)
    {
        const float fade = 1 - it->age / kFlashLife;
        r->FillRect(it->x - it->width / 2, it->y - it->height / 2, it->width, it->height, SCREEN_COLOR((int) (190 * fade), 255, (int) (200 * fade), (int) (160 * fade)));
    }

    mFlock.render();
    mLost.render();
    renderSlam(0);
    renderSlam(1);

    WFont * font = WResourceManager::Instance()->GetWFont(Fonts::MAIN_FONT);
    for (vector<Number>::iterator it = mNumbers.begin(); it != mNumbers.end(); ++it)
    {
        const float left = kNumberLife - it->age;
        const int alpha = (int) (255 * MIN(1.0f, left / 0.35f));
        const float base = it->target == mpDuelLayers->getRenderedPlayer() || it->target == mpDuelLayers->getRenderedPlayerOpponent() ? 2.0f : 1.5f;
        const float scale = base * (1 + 0.9f * expf(-it->age * 13));

        char text[32];
        snprintf(text, sizeof(text), it->kind == POISON ? _("%+i poison").c_str() : "%+i", it->amount);
        PIXEL_TYPE color = SCREEN_COLOR(alpha, 255, 76, 48);
        if (it->kind == LIFE)
            color = SCREEN_COLOR(alpha, 120, 255, 120);
        else if (it->kind == POISON)
            color = SCREEN_COLOR(alpha, 190, 240, 70);

        font->SetScale(it->kind == POISON ? scale * 0.7f : scale);
        const float y = it->y - font->GetHeight() * font->GetScale() / 2;
        font->SetColor(SCREEN_COLOR(alpha * 3 / 4, 0, 0, 0));
        for (int dx = -1; dx <= 1; dx += 2)
            for (int dy = -1; dy <= 1; dy += 2)
                font->DrawString(text, it->x + dx * 1.2f, y + dy * 1.2f, JGETEXT_CENTER);
        font->SetColor(color);
        font->DrawString(text, it->x, y, JGETEXT_CENTER);
    }
    font->SetScale(DEFAULT_MAIN_FONT_SCALE);
}
