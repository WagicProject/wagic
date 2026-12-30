/*
* CardGui.cpp
* This class is in charge of rendering Cards on the screen
*/

#include "PrecompiledHeader.h"

#include "JGE.h"
#include "CardGui.h"
#include "FoilFinish.h"
#include "ManaCostHybrid.h"
#include "ExtraCost.h"
#include "Subtypes.h"
#include "Translate.h"
#include "MTGDefinitions.h"
#include "GameObserver.h"
#include <Vector2D.h>
#include "Counters.h"
#include "ModRules.h"
#include "CardDescriptor.h"
#include "GameApp.h"

const float CardGui::Width = 28.0;
const float CardGui::Height = 40.0;
const float CardGui::BigWidth = 200.0;
const float CardGui::BigHeight = 285.0;

const float kWidthScaleFactor = 0.8f;

map<string, string> CardGui::counterGraphics;

namespace
{
    inline float SineHelperFunction(const float& value)
    {
        return sinf(2 * M_PI * (value) / 256.0f);
    }

    inline float CosineHelperFunction(const float& value)
    {
        return cosf(2 * M_PI * (value - 35) / 256.0f);
    }

    //A symbol with something written on it, as generic mana (on a plain disc: the sign on the colorless ball of the theme would
    //hide it) or mana that can be paid with life (on its color). size 1 is as large as the balls of 32 points
    void drawWrittenSymbol(WFont * font, const string& text, int icon, float x, float y, float size, int alpha)
    {
        JRenderer * renderer = JRenderer::GetInstance();
        if (!icon)
            renderer->FillCircle(x, y, 14 * size, ARGB(alpha, 186, 179, 170));
        else if (manaIcons[icon].get())
        {
            renderer->RenderQuad(manaIcons[icon].get(), x, y, 0, size, size);
            renderer->FillCircle(x, y, 9.5f * size, ARGB(alpha * 2 / 3, 235, 230, 220));
        }
        const float scale = font->GetScale();
        const PIXEL_TYPE color = font->GetColor();
        font->SetColor(ARGB(alpha, 0, 0, 0));
        font->SetScale(1);
        const float width = font->GetStringWidth(text.c_str()), height = font->GetHeight();
        const float fit = std::min(31 * size / height, 22 * size / width);
        font->SetScale(fit);
        font->DrawString(text, x - width * fit / 2, y - height * 0.41f * fit + 0.5f); //the middle of a digit is there
        font->SetScale(scale);
        font->SetColor(color);
    }

    int iconOf(char letter)
    {
        const size_t at = string("cgurbw").find(letter); //in the order of the colors
        return at == string::npos || at >= manaIcons.size() ? -1 : (int) at;
    }

    //One symbol of a rules text: "T", "2", "G", "G/W", "(g/w)", "WB", "R/P", "p(R)". False if it is none
    bool drawSymbolInText(WFont * font, const string& token, float x, float y, float size, int alpha)
    {
        string name;
        for (size_t i = 0; i < token.size(); ++i)
            if (!strchr("()/", token[i])) name += (char) tolower((unsigned char) token[i]);
        if (name.empty() || name.size() > 3) return false;
        const bool number = name.find_first_not_of("0123456789") == string::npos;
        if (number || (name.size() == 1 && strchr("xyztqes", name[0])))
        {
            if (!number) name[0] = (char) toupper(name[0]);
            drawWrittenSymbol(font, name, 0, x, y, size, alpha);
            return true;
        }
        if (name.size() == 1)
        {
            if (iconOf(name[0]) < 0 || !manaIcons[iconOf(name[0])].get()) return false;
            JRenderer::GetInstance()->RenderQuad(manaIcons[iconOf(name[0])].get(), x, y, 0, size, size);
            return true;
        }
        if (name.size() != 2) return false;
        if (name[0] == 'p') std::swap(name[0], name[1]);
        const int second = iconOf(name[1]);
        if (name[1] == 'p' && iconOf(name[0]) > 0) //mana or 2 life
        {
            drawWrittenSymbol(font, "P", iconOf(name[0]), x, y, size, alpha);
            return true;
        }
        const int first = iconOf(name[0]);
        if (second < 0 || (first < 0 && !isdigit((unsigned char) name[0]))) return false;
        const float part = size * 0.72f, shift = 5 * size;
        if (first < 0)
            drawWrittenSymbol(font, name.substr(0, 1), 0, x - shift, y - shift, part, alpha);
        else if (manaIcons[first].get())
            JRenderer::GetInstance()->RenderQuad(manaIcons[first].get(), x - shift, y - shift, 0, part, part);
        if (manaIcons[second].get())
            JRenderer::GetInstance()->RenderQuad(manaIcons[second].get(), x + shift, y + shift, 0, part, part);
        return true;
    }

    //A line of a rules text, with pictures for {T}, {2} or {G}. (The font for Chinese also has some for its own letters.)
    void drawRules(WFont * font, const string& line, float x, float y, int alpha)
    {
        const float scale = font->GetScale(), side = 12 * scale, middle = 7.2f * scale;
        size_t start = 0;
        while (start < line.size())
        {
            const size_t open = line.find('{', start);
            const size_t close = open == string::npos ? string::npos : line.find('}', open);
            const string before = line.substr(start, close == string::npos ? string::npos : open - start);
            font->DrawString(before, x, y);
            x += font->GetStringWidth(before.c_str());
            if (close == string::npos) break;
            const string token = line.substr(open + 1, close - open - 1);
            if (drawSymbolInText(font, token, x + side / 2, y + middle, side / 30, alpha))
                x += side;
            else
            {
                font->DrawString("(" + token + ")", x, y);
                x += font->GetStringWidth(("(" + token + ")").c_str());
            }
            start = close + 1;
        }
    }
}

CardGui::CardGui(MTGCardInstance* card, float x, float y)
    : PlayGuiObject(Height, x, y, 0, false), card(card)
{
}
CardGui::CardGui(MTGCardInstance* card, const Pos& ref)
    : PlayGuiObject(Height, ref, 0, false), card(card)
{
}

float CardView::GetCenterX()
{
    bool largeCard = mHeight == BigHeight;

    float centerX = x + (largeCard ? BigWidth : Width) * 0.5f * zoom;
    return centerX;
}

float CardView::GetCenterY()
{
    bool largeCard = mHeight == BigHeight;

    float centerY = y + (largeCard ? BigHeight : Height) * 0.5f * zoom;
    return centerY;
}


CardView::CardView(const SelectorZone owner, MTGCardInstance* card, float x, float y)
    : CardGui(card, x, y), owner(owner)
{
    const Pos* ref = card->view;
    while (card)
    {
        if (ref == card->view)
            card->view = this;
        card = card->next;
    }
}

CardView::CardView(const SelectorZone owner, MTGCardInstance* card, const Pos& ref)
    : CardGui(card, ref), owner(owner)
{
    const Pos* r = card->view;
    while (card)
    {
        if (r == card->view)
            card->view = this;
        card = card->next;
    }
}

CardView::~CardView()
{
    if (card)
    {
        const Pos* r = this;
        while (card)
        {
            if (r == card->view)
                card->view = NULL;
            card = card->next;
        }
    }
}

void CardGui::Update(float dt)
{
    PlayGuiObject::Update(dt);
}

void CardGui::DrawCard(const Pos& inPosition, int inMode, bool thumb, bool noborder, bool gdv)
{
    DrawCard(card, inPosition, inMode, thumb, noborder, gdv);
}

static bool hasDuelFoil(MTGCardInstance * card, GameObserver * game)
{
    return game && !game->foilPrintings.empty() && card->owner && card->model
        && !card->isToken && !card->morphed && !card->hasCopiedToken
        && game->getPlayersNumber() == 2 && card->owner == game->localPlayer()
        && game->foilPrintings.count(card->model->getMTGId());
}

void CardGui::DrawFoil(JQuad * card, float x, float y, float rotation, float scaleX, float scaleY, int alpha)
{
    if (options[Options::NOFOILEFFECTS].number) return;
    WResourceManager * resources = WResourceManager::Instance();
    JQuadPtr back = resources->GetQuad(kGenericCardID);
    JQuadPtr thumbBack = resources->GetQuad(kGenericCardThumbnailID);
    if ((back && card->mTex == back->mTex) || (thumbBack && card->mTex == thumbBack->mTex))
        return;
    JQuadPtr atlas = resources->RetrieveTempQuad("foil_prism.png");
    if (!atlas) return;
    // A pre-rounded still reflection keeps small battlefield cards to one extra draw.
    const float w=card->mWidth*scaleX, h=card->mHeight*scaleY;
    JQuad shine(atlas->mTex,128,0,128,180);
    shine.SetHotSpot(64,90);
    shine.SetColor(ARGB(alpha,255,255,255));
    JRenderer::GetInstance()->RenderQuad(&shine,x,y,rotation,w/128,h/180);
    if (h<90 || w<=0) return;
    InspectTilt flat;
    CardPose pose(x,y,w,h,flat);
    pose.sr=sinf(rotation);
    pose.cr=cosf(rotation);
    // Large cards without a stick still catch the light occasionally.
    const float along=((unsigned)JGE::GetInstance()->GetTime()%4200u)/700.f-1;
    FoilFinish::gleam(pose,atlas->mTex,along,true,alpha);
}

void CardGui::DrawCard(MTGCard* inCard, const Pos& inPosition, int inMode, bool thumb, bool noborder, bool gdv, bool foil)
{
    switch (inMode)
    {
    case DrawMode::kNormal:
        RenderBig(inCard, inPosition, thumb, noborder, gdv, foil);
        break;
    case DrawMode::kText:
        AlternateRender(inCard, inPosition);
        break;
    default:
        break;
    }
}

void CardGui::Render()
{
    GameObserver * game = card->getObserver();
    WFont * mFont = game?game->getResourceManager()->GetWFont(Fonts::MAIN_FONT):WResourceManager::Instance()->GetWFont(Fonts::MAIN_FONT);
    JRenderer * renderer = JRenderer::GetInstance();
    TargetChooser * tc = NULL;

    if (game)
        tc = game->getCurrentTargetChooser();

    bool alternate = true;
    const bool rich = hasDuelFoil(card, game) && !options[Options::NOFOILEFFECTS].number;
    const int ink = rich ? TEXTURE_SUB_FOIL : CACHE_NORMAL;
    JQuadPtr quad = game ? game->getResourceManager()->RetrieveCard(card, CACHE_THUMB, ink)
                         : WResourceManager::Instance()->RetrieveCard(card, CACHE_THUMB, ink);
    if(card && !card->isToken && card->name != card->model->data->name)
    {
        MTGCard * fcard = MTGCollection()->getCardByName(card->name);
        quad = game->getResourceManager()->RetrieveCard(fcard, CACHE_THUMB, ink);
    }
    if (game && card->hasCopiedToken && !quad.get())
    {
        MTGCard * tcard = MTGCollection()->getCardById(abs(card->copiedID));
        quad = game->getResourceManager()->RetrieveCardToken(tcard, CACHE_THUMB, 1, abs(card->copiedID));
    }
    if (quad.get())
        alternate = false;
    else
        quad = AlternateThumbQuad(card);

    float cardScale = quad ? 38 / quad->mHeight : 1;
    //I want the below for melded cards but I dont know how to adjust everything else
    //to look neat and clean. leaving this here incase someone else wants to pretty up the p/t box
    //and line up the position.
   /* if (card->MeldedFrom.size())
        cardScale = cardScale + (10 / quad->mHeight);*/
    float scale = actZ * cardScale;

    JQuadPtr shadow;
    if (actZ > 1)
    {
        shadow = game? game->getResourceManager()->GetQuad("shadow"):WResourceManager::Instance()->GetQuad("shadow");
        if (shadow) 
        {
            shadow->SetColor(ARGB(static_cast<unsigned char>(actA)/2,255,255,255));
            renderer->RenderQuad(shadow.get(), actX + (actZ - 1) * 15, actY + (actZ - 1) * 15, actT, 28 * actZ / 16, 40 * actZ / 16);
        }
    }

    JQuadPtr extracostshadow;
    if (card->isExtraCostTarget)
    {
        extracostshadow = card->getObserver()->getResourceManager()->GetQuad("extracostshadow");
        if (extracostshadow) 
        {
            extracostshadow->SetColor(ARGB(static_cast<unsigned char>(actA)/2,100,0,0));
            renderer->RenderQuad(extracostshadow.get(), actX + (actZ - 1) * 15, actY + (actZ - 1) * 15, actT, 28 * actZ / 16, 40 * actZ / 16);
        }
    }

    if(game && game->connectRule)
    {
        // Am I a parent of a selected card, or am I a parent and myself being selected?
        bool isActiveConnectedParent = mHasFocus && card->childrenCards.size();
        if (!isActiveConnectedParent)
        {
            for (size_t i = 0; i < card->childrenCards.size(); ++i)
            {
                MTGCardInstance * child = card->childrenCards[i];
                if (CardView* cv = dynamic_cast<CardView*>(child->view.get()))
                {
                    if (cv->mHasFocus)
                    {
                        isActiveConnectedParent = true;
                        break;
                    }
                }
            }
        }
        if (isActiveConnectedParent)
        {
            JQuadPtr white = card->getObserver()->getResourceManager()->GetQuad("white");
            if(white)
            {
                white->SetColor(ARGB(255,230,50,50));
                renderer->RenderQuad(white.get(), actX, actY, actT, 30 * actZ / 16, 42 * actZ / 16);
            }
        }

        // Am I a child of a selected card, or am I a child and myself being selected?
        bool isActiveConnectedChild = mHasFocus && card->parentCards.size();
        if (!isActiveConnectedChild)
        {
            for (size_t i = 0; i < card->parentCards.size(); ++i)
            {
                MTGCardInstance * parent = card->parentCards[i];
                if (CardView* cv = dynamic_cast<CardView*>(parent->view.get()))
                {
                    if (cv->mHasFocus)
                    {
                        isActiveConnectedChild = true;
                        break;
                    }
                }
            }
        }
        if (isActiveConnectedChild)
        {
            JQuadPtr white = card->getObserver()->getResourceManager()->GetQuad("white");
            if(white)
            {
                white->SetColor(ARGB(255,0,0,255));
                renderer->RenderQuad(white.get(), actX, actY, actT, 30 * actZ / 16, 42 * actZ / 16);
            }
        }
    }
    if (quad)
    {
        quad->SetColor(ARGB(static_cast<unsigned char>(actA),255,255,255));
        //fake border...
        JQuadPtr fakeborder;
        JQuadPtr highlightborder;
        fakeborder = game? game->getResourceManager()->GetQuad("white"):WResourceManager::Instance()->GetQuad("white");
        highlightborder = fakeborder;
        if(fakeborder)
        {
            if(game)
            {
                if(card->has(Constants::PAYZERO) ||
                    ((card->has(Constants::CANPLAYFROMGRAVEYARD) || card->has(Constants::TEMPFLASHBACK) || card->getManaCost()->getFlashback() || card->getManaCost()->getRetrace()) && game->isInGrave(card)) ||
                    (((card->has(Constants::FORETELL) && card->foretellTurn > -1 && game->turn > card->foretellTurn) || card->has(Constants::CANPLAYFROMEXILE)) && game->isInExile(card)))
                    fakeborder->SetColor(ARGB((int)(actA),7,235,7)); //green border
                else if(card->isCommander)
                    fakeborder->SetColor(ARGB((int)(actA),255,255,255)); //white border for commanders
                else
                    fakeborder->SetColor(ARGB((int)(actA),15,15,15));
            }
            else
                fakeborder->SetColor(ARGB((int)(actA),15,15,15));

            renderer->RenderQuad(fakeborder.get(), actX, actY, actT, (29 * actZ + 1) / 16, 42 * actZ / 16);
        }
        //draw border for highlighting
        if (game)
        {
            if (card && card->forcedBorderA && highlightborder)
            {
                highlightborder->SetColor(ARGB(95,255,0,0));
                renderer->RenderQuad(highlightborder.get(), actX, actY, actT, (30 * actZ + 1) / 16, 43 * actZ / 16);
            }
            if (card && card->forcedBorderB && highlightborder)
            {
                highlightborder->SetColor(ARGB(95,0,245,0));
                renderer->RenderQuad(highlightborder.get(), actX, actY, actT, (30 * actZ + 1) / 16, 43 * actZ / 16);
            }
            if(card->myPair && card->myPair->isInPlay(game) && highlightborder)
            {
                if(mHasFocus)
                {
                    highlightborder->SetColor(ARGB(200,7,98,248));
                    renderer->RenderQuad(highlightborder.get(), actX, actY, actT, (30 * actZ + 1) / 16, 43 * actZ / 16);
                }
                if(CardView* cv = dynamic_cast<CardView*>(card->myPair->view.get()))
                {
                    if(cv->mHasFocus)
                    {
                        highlightborder->SetColor(ARGB(200,57,28,248));
                        renderer->RenderQuad(highlightborder.get(), actX, actY, actT, (30 * actZ + 1) / 16, 43 * actZ / 16);
                    }
                }
            }
            if(card->shackled && card->shackled->isInPlay(game) && highlightborder)
            {
                if(mHasFocus)
                {
                    if(card->has(Constants::SHACKLER))
                        highlightborder->SetColor(ARGB(200,7,98,248));
                    else
                        highlightborder->SetColor(ARGB(200,57,28,248));

                    renderer->RenderQuad(highlightborder.get(), actX, actY, actT, (30 * actZ + 1) / 16, 43 * actZ / 16);
                }
                if(CardView* cv = dynamic_cast<CardView*>(card->shackled->view.get()))
                {
                    if(cv->mHasFocus)
                    {
                        if(!card->shackled->has(Constants::SHACKLER))
                            highlightborder->SetColor(ARGB(200,7,98,248));
                        else
                            highlightborder->SetColor(ARGB(200,57,28,248));

                        renderer->RenderQuad(highlightborder.get(), actX, actY, actT, (30 * actZ + 1) / 16, 43 * actZ / 16);
                    }
                }
            }
        }
        //draw the card image
        renderer->RenderQuad(quad.get(), actX, actY, actT, scale, scale);
        if (!alternate && rich)
            DrawFoil(quad.get(), actX, actY, actT, scale, scale, (int) actA);
    }

    if (alternate)
    {
        mFont->SetColor(ARGB(static_cast<unsigned char>(actA), 0, 0, 0));
        mFont->SetScale(DEFAULT_MAIN_FONT_SCALE * 0.5f * actZ);
        mFont->DrawString(_(card->getName()), actX - actZ * Width / 2 + 1, actY - actZ * Height / 2 + 1);
        mFont->SetScale(DEFAULT_MAIN_FONT_SCALE);

        JQuadPtr icon;
        if (card->hasSubtype("plains"))
            icon = game?game->getResourceManager()->GetQuad("c_white"):WResourceManager::Instance()->GetQuad("c_white");
        else if (card->hasSubtype("swamp"))
            icon = game?game->getResourceManager()->GetQuad("c_black"):WResourceManager::Instance()->GetQuad("c_black");
        else if (card->hasSubtype("forest"))
            icon = game?game->getResourceManager()->GetQuad("c_green"):WResourceManager::Instance()->GetQuad("c_green");
        else if (card->hasSubtype("mountain"))
            icon = game?game->getResourceManager()->GetQuad("c_red"):WResourceManager::Instance()->GetQuad("c_red");
        else if (card->hasSubtype("island"))
            icon = game?game->getResourceManager()->GetQuad("c_blue"):WResourceManager::Instance()->GetQuad("c_blue");
        if (icon.get())
        {
            icon->SetColor(ARGB(static_cast<unsigned char>(actA),255,255,255));
            renderer->RenderQuad(icon.get(), actX, actY, actT);
            icon->SetColor(ARGB(255,255,255,255)); //Putting color back as this quad is shared
        }

    }
    JQuadPtr mor;
    if((card->isMorphed||(card->name == "Morph" && card->isACopier)) && !alternate)
    {
        mor = card->getObserver()->getResourceManager()->RetrieveTempQuad("morph.jpg");
        if (mor &&  mor->mTex) {
            mor->SetHotSpot(static_cast<float> (mor->mTex->mWidth / 2), static_cast<float> (mor->mTex->mHeight / 2));
            mor->SetColor(ARGB(255,255,255,255));
            renderer->RenderQuad(mor.get(), actX, actY, actT,scale, scale);
        }
    }

    //draw line
    if (game)
    {
        //choose attacker mask (first what is quick to know: hasPossibleAttackers looks at all the cards, and this is done for each card)
        if(game->getCurrentGamePhase() > MTG_PHASE_FIRSTMAIN && game->getCurrentGamePhase() < MTG_PHASE_SECONDMAIN
            && card->controller() == game->currentPlayer && card->controller()->isHuman() && game->currentPlayer->hasPossibleAttackers())
        {
            if(card->isInPlay(game) && card->isCreature() 
                && ((!card->canAttack() || (card->attackCost > 0)) && (!card->canAttack(true) || (card->attackPlaneswalkerCost > 0)))
                && !card->isPhased && !card->didattacked )
            {
                if(game->getCurrentGamePhase() > MTG_PHASE_FIRSTMAIN 
                    && game->getCurrentGamePhase() < MTG_PHASE_SECONDMAIN 
                    && card->controller() == game->currentPlayer )
                {
                    JQuadPtr ssMask = card->getObserver()->getResourceManager()->GetQuad("white");
                    if(card->controller()->isHuman() && ssMask)
                    {
                        ssMask->SetColor(ARGB(170,64,64,64));
                        renderer->RenderQuad(ssMask.get(), actX, actY, actT, (27 * actZ + 1) / 16, 40 * actZ / 16);
                    }
                }
            }
        }

        if (card && card->forcedBorderA)
        {
            if(card->isTapped())
            {
                if(mHasFocus)
                    renderer->DrawRoundRect(actX - (scale * quad->mWidth / 2)-10,actY - (scale * quad->mHeight / 2)+6.5f, (scale * quad->mHeight)-0.02f, (scale * quad->mWidth)-0.02f, 1.8f,ARGB(250,255,0,0));
                else
                    renderer->DrawRoundRect(actX - (scale * quad->mWidth / 2)-8,actY - (scale * quad->mHeight / 2)+4, (scale * quad->mHeight)-0.02f, (scale * quad->mWidth)-0.02f, 1.8f,ARGB(250,255,0,0));
            }
            else
                renderer->DrawRoundRect(actX - (scale * quad->mWidth / 2)-2,actY - (scale * quad->mHeight / 2)-2, (scale * quad->mWidth)-0.02f, (scale * quad->mHeight)-0.02f, 1.8f,ARGB(250,255,0,0));
        }
        if (card && card->forcedBorderB)
        {
            if(card->isTapped())
            {
                if(mHasFocus)
                    renderer->DrawRoundRect(actX - (scale * quad->mWidth / 2)-10,actY - (scale * quad->mHeight / 2)+6.5f, (scale * quad->mHeight)-0.02f, (scale * quad->mWidth)-0.02f, 1.8f,ARGB(250,0,255,0));
                else
                    renderer->DrawRoundRect(actX - (scale * quad->mWidth / 2)-8,actY - (scale * quad->mHeight / 2)+4, (scale * quad->mHeight)-0.02f, (scale * quad->mWidth)-0.02f, 1.8f,ARGB(250,0,255,0));
            }
            else
                renderer->DrawRoundRect(actX - (scale * quad->mWidth / 2)-2,actY - (scale * quad->mHeight / 2)-2, (scale * quad->mWidth)-0.02f, (scale * quad->mHeight)-0.02f, 1.8f,ARGB(250,0,255,0));
       }
    }

    // Render a mask over the card, if set
    if (mask && quad)
        JRenderer::GetInstance()->FillRect(actX - (scale * quad->mWidth / 2),actY - (scale * quad->mHeight / 2), scale * quad->mWidth, scale* quad->mHeight, mask);

    if ((tc && tc->alreadyHasTarget(card)) || (game && card == game->mLayers->actionLayer()->currentActionCard))//paint targets red.
    {
        JQuadPtr rMask = card->getObserver()->getResourceManager()->GetQuad("white");
        rMask->SetColor(ARGB(128,255,0,0));//red
        renderer->RenderQuad(rMask.get(), actX, actY, actT, (27 * actZ + 1) / 16, 40 * actZ / 16);
    }
    if(tc && tc->source && tc->source->view && tc->source->view->actZ >= 1.3 && card == tc->source)//paint the source green while infocus.
    {
        JQuadPtr gMask = card->getObserver()->getResourceManager()->GetQuad("white");
        gMask->SetColor(ARGB(128,0,255,0));//green
        renderer->RenderQuad(gMask.get(), actX, actY, actT, (27 * actZ + 1) / 16, 40 * actZ / 16);
    }

    //draws the numbers power/toughness
    if (card->isCreature())
    {
        mFont->SetScale(DEFAULT_MAIN_FONT_SCALE);
        char buffer[200];
        sprintf(buffer, "%i/%i", card->power, card->life);
         //move up the p/t box by increasing ymody
         float ymody = ((card->isAttacker()||card->isDefenser())&&card->isTapped())?-6.0f:0.0f;
        renderer->FillRect(actX - (13 * actZ), actY + ymody + 4 * actZ, 25.5f * actZ, 14 * actZ,
            ARGB(((static_cast<unsigned char>(actA))/2),0,0,0));
        renderer->DrawRect(actX - (13 * actZ), actY + ymody + 4 * actZ, 25.5f * actZ, 14 * actZ,
            ARGB(((static_cast<unsigned char>(actA))),20,20,20));
        //damaged or buffed or powered down        
        if(card->wasDealtDamage > 0 && card->life <= 2)
            mFont->SetColor(ARGB(static_cast<unsigned char>(actA),255,0,0));//red critical and damaged
        else if(card->wasDealtDamage == 0 && card->pbonus < 0)
            mFont->SetColor(ARGB(static_cast<unsigned char>(actA),216,191,216));//thistle powered down
        else if(card->wasDealtDamage == 0 && card->pbonus >= 3)
            mFont->SetColor(ARGB(static_cast<unsigned char>(actA),255,255,0));//yellow buff
        else if(card->hasType("legendary") && card->hasType("eldrazi") && !card->has(Constants::CHANGELING))
            mFont->SetColor(ARGB(static_cast<unsigned char>(actA),238,130,238));//violet legendary eldrazi
        else
            mFont->SetColor(ARGB(static_cast<unsigned char>(actA),255,255,255));//white default
        mFont->SetScale(actZ);
        mFont->SetScale(actZ);
        float halfbufferW = (mFont->GetStringWidth(buffer))/2;
        mFont->DrawString(buffer, actX - halfbufferW, actY + ymody + 7 * actZ);
        mFont->SetScale(1);
    }

    string buff = "";
    string starMark = "";
    if(card->exerted)
        starMark += "exerted";
    if(card->isToken && !card->isACopier)
        buff = "T";
    if(card->isToken && card->isACopier)
        buff = "CT";
    if(!card->isToken && card->isACopier)
        buff = "C";
    buff = starMark + buff;
    //if(card->has(Constants::PAYZERO))
        //buff += "Z";
    if(card->chooseacolor >= 1)
    {
        if(card->chooseacolor == 1)
        {
            renderer->FillRect(actX - 10 * actZ, actY - (1 * actZ), 6.f,6.f,ARGB(255,0,255,0));
            renderer->DrawRect(actX - 10 * actZ, actY - (1 * actZ), 6.f,6.f,ARGB(180,10,10,10));
        }
        else if(card->chooseacolor == 2)
        {
            renderer->FillRect(actX - 10 * actZ, actY - (1 * actZ), 6.f,6.f,ARGB(255,0,206,209));
            renderer->DrawRect(actX - 10 * actZ, actY - (1 * actZ), 6.f,6.f,ARGB(180,10,10,10));
        }
        else if(card->chooseacolor == 3)
        {
            renderer->FillRect(actX - 10 * actZ, actY - (1 * actZ), 6.f,6.f,ARGB(255,255,0,0));
            renderer->DrawRect(actX - 10 * actZ, actY - (1 * actZ), 6.f,6.f,ARGB(180,10,10,10));
        }
        else if(card->chooseacolor == 4)
        {
            renderer->FillRect(actX - 10 * actZ, actY - (1 * actZ), 6.f,6.f,ARGB(255,20,20,20));
            renderer->DrawRect(actX - 10 * actZ, actY - (1 * actZ), 6.f,6.f,ARGB(180,210,210,210));
        }
        else if(card->chooseacolor == 5)
        {
            renderer->FillRect(actX - 10 * actZ, actY - (1 * actZ), 6.f,6.f,ARGB(255,250,235,215));
            renderer->DrawRect(actX - 10 * actZ, actY - (1 * actZ), 6.f,6.f,ARGB(180,10,10,10));
        }
    }
    if(card->chooseasubtype.size() && !alternate && game)
    {
        mFont->SetScale(DEFAULT_MAIN_FONT_SCALE);
        char buffer[200];
        sprintf(buffer, "%s", card->chooseasubtype.c_str());
        mFont->SetColor(ARGB(static_cast<unsigned char>(actA),255,215,0));//Gold indicator
        mFont->SetScale(0.8f);
        mFont->DrawString(buffer, actX - 10 * actZ, actY - (25.3f * actZ));
        mFont->SetScale(1);
    }
    if(card->chooseaname.size() && !alternate && game)
    {
        mFont->SetScale(DEFAULT_MAIN_FONT_SCALE);
        char buffer[200];
        sprintf(buffer, "%s", card->chooseaname.c_str());
        mFont->SetColor(ARGB(static_cast<unsigned char>(actA),255,215,0));//Gold indicator
        mFont->SetScale(0.8f);
        mFont->DrawString(buffer, actX - 10 * actZ, actY - (25.3f * actZ));
        mFont->SetScale(1);
    }
    if(!alternate && buff != "" && game)
    {
        mFont->SetScale(DEFAULT_MAIN_FONT_SCALE);
        char buffer[200];
        sprintf(buffer, "%s", buff.c_str());
        mFont->SetColor(ARGB(static_cast<unsigned char>(actA),255,215,0));//Gold indicator
        mFont->SetScale(actZ);
        mFont->DrawString(buffer, actX - 10 * actZ, actY - (18.3f * actZ));
        mFont->SetScale(1);
    }
#if !defined (PSP)
    if(game && game->gameType() == GAME_TYPE_MOMIR)
    {
        if(game->isInHand(card) && !card->controller()->isAI())
        {
            if ((game->currentPlayer != card->controller()) || (card->controller()->game->playRestrictions->canPutIntoZone(card, card->controller()->game->inPlay) == PlayRestriction::CANT_PLAY))
            {
                mFont->SetScale(0.4f);
                mFont->SetColor(ARGB(static_cast<unsigned char>(actA),255,0,0));
                mFont->SetScale(actZ);
                mFont->DrawString("+", actX - 12 * actZ, actY - (18.8f * actZ));
                mFont->SetScale(1);
            }
            else
            {
                mFont->SetScale(0.4f);
                mFont->SetColor(ARGB(static_cast<unsigned char>(actA),0,255,0));
                mFont->SetScale(actZ);
                mFont->DrawString("+", actX - 12 * actZ, actY - (18.8f * actZ));
                mFont->SetScale(1);
            }
        }
    }
#endif
    if (card->counters->mCount > 0)
    {
        unsigned c = -1;
        for (int i = 0; i < card->counters->mCount; i++)
        {
            if (card->counters->counters[i]->name != "")
                c = i;
            break;
        }
        if (c + 1)
        {
            mFont->SetScale(DEFAULT_MAIN_FONT_SCALE);
            char buffer[200];
            sprintf(buffer, "%i", card->counters->counters[0]->nb);
            mFont->SetColor(ARGB(static_cast<unsigned char>(actA),255,255,255));
            mFont->SetScale(actZ);
            mFont->DrawString(buffer, actX - 10 * actZ, actY - (10.8f * actZ));
            mFont->SetScale(1);
        }
    }

    //shadow that covers the whole card for targetchooser...
    if (tc && !tc->canTarget(card))
    {
        if (!shadow)
            shadow = card->getObserver()->getResourceManager()->GetQuad("shadow");
        if (shadow)
        {
            shadow->SetColor(ARGB(190,255,255,255));
            renderer->RenderQuad(shadow.get(), actX, actY, actT, (28 * actZ + 1) / 16, 40 * actZ / 16);
        }
    }
    
    //for necro
    if(game)
    {
        if (!shadow)
            shadow = card->getObserver()->getResourceManager()->GetQuad("shadow");
        if (shadow)
        {
            int myA = 0;
            if(game && card->has(Constants::NECROED))//no peeking...
                myA = 255;
            else
                myA = 0;
            
            shadow->SetColor(ARGB(myA,255,255,255));
            if(myA > 0)
                renderer->RenderQuad(shadow.get(), actX, actY, actT, (28 * actZ + 1) / 16, 40 * actZ / 16);
        }
    }

    PlayGuiObject::Render();
}

JQuadPtr CardGui::AlternateThumbQuad(MTGCard * card)
{
    JQuadPtr q;
    vector<ModRulesBackGroundCardGuiItem *>items = gModRules.cardgui.background;
    ModRulesBackGroundCardGuiItem * item;
    int numItems = (int)items.size();
    if (card->data->countColors() > 1)
    {
         item = items[numItems-1];
    }
    else
    {
        item = items[card->data->getColor()];
    }
    
    
    q = WResourceManager::Instance()->RetrieveTempQuad(item->mDisplayThumb);
    items.clear();  
    if (q && q->mTex)
        q->SetHotSpot(static_cast<float> (q->mTex->mWidth / 2), static_cast<float> (q->mTex->mHeight / 2));
    return q;
}

// Expand only the visible text. The shared primitive and its rules stay untouched.
static const vector<string>& readingText(MTGCard * card)
{
    const vector<string>& lines = card->data->getFormattedText();
    MTGCardInstance * live = dynamic_cast<MTGCardInstance*>(card);
    if (options[Options::NOREMINDERS].number || lines.empty() || lines.size() > 8
        || (live && live->counters && live->counters->mCount)) return lines;
    static const char * const words[][2] = {
        {"flying", "Only flying or reach can block this"},
        {"reach", "Can block flying creatures"},
        {"haste", "Can attack and tap right away"},
        {"trample", "Excess combat damage can hit the defender"},
        {"vigilance", "Attacking does not tap this"},
        {"first strike", "Deals combat damage before normal damage"},
        {"double strike", "Deals both first and normal combat damage"},
        {"defender", "Cannot attack"},
        {"fear", "Only black or artifact creatures can block"},
        {"menace", "Needs at least two blockers"},
        {"lifelink", "Its damage also gains you that much life"},
        {"deathtouch", "Any damage it deals to a creature is lethal"},
        {"flash", "Cast whenever you could cast an instant"},
        {"hexproof", "Opponents cannot target this"},
        {"shroud", "Nobody can target this"},
        {"indestructible", "Survives lethal damage and destroy effects"},
        {"regenerate", "Next destruction this turn taps it, heals damage and removes it from combat instead"},
        {"scry", "Look at that many top cards and put any on the bottom"},
        {"mill", "Move top cards from library to graveyard"},
        {"discard", "Put a card from hand into the graveyard"},
        {"sacrifice", "Put your permanent into the graveyard"},
        {"equip", "Pay to attach to your creature as a sorcery"},
        {"enchant", "Attach this Aura to the stated kind of target"},
        {"cycling", "Pay and discard this to draw a card"},
        {"kicker", "Pay extra when casting for a bonus"},
        {"flashback", "Cast from the graveyard then exile it"},
        {"ward", "Opponents pay extra to target this or their spell or ability is countered"},
        {"islandwalk", "Unblockable if defender has an Island"},
        {"forestwalk", "Unblockable if defender has a Forest"},
        {"mountainwalk", "Unblockable if defender has a Mountain"},
        {"swampwalk", "Unblockable if defender has a Swamp"},
        {"plainswalk", "Unblockable if defender has a Plains"},
        {"protection from", "Cannot be damaged, attached to, blocked or targeted by"},
        {"exile", "Move out of play, separate from the graveyard"},
        {"affinity", "Costs one less generic mana per matching permanent"},
        {"prowess", "Gets +1/+1 this turn for each noncreature spell you cast"},
        {"convoke", "Tap creatures to help pay for this"},
        {"surveil", "Look at top cards and put any in the graveyard"},
        {"persist", "Returns with a -1/-1 counter if it died without one"}
    };
    static vector<string> source, expanded;
    if (source == lines) return expanded;
    source = lines;
    expanded = lines;
    string raw;
    for (size_t i = 0; i < lines.size(); ++i)
    {
        if (i && raw.size() && raw[raw.size()-1] != ' ') raw += ' ';
        raw += lines[i];
    }
    string lower = raw;
    for (size_t n = 0; n < lower.size(); ++n) lower[n] = (char)tolower((unsigned char)lower[n]);
    WFont * font = WResourceManager::Instance()->GetWFont(Fonts::MAGIC_FONT);
    for (size_t i = 0; i < sizeof(words)/sizeof(*words); ++i)
    {
        size_t start = lower.find(words[i][0]);
        if (start == string::npos || (start && isalpha((unsigned char)lower[start-1]))) continue;
        size_t end = start + strlen(words[i][0]);
        if (end < lower.size() && isalpha((unsigned char)lower[end])) continue;
        size_t open = lower.rfind('(', start);
        if (open != string::npos && lower.find(')', open) >= start) continue;
        if (lower.compare(end, 2, " (") == 0) continue;
        string hint = " (" + _(words[i][1]) + ")";
        string candidate = raw.substr(0,end) + hint + raw.substr(end);
        vector<string> result;
        font->FormatText(candidate, result);
        if (!result.empty() && result.size() <= 9)
        {
            expanded.swap(result);
            raw.insert(end, hint);
            lower.insert(end, hint.size(), ' ');
        }
    }
    return expanded;
}

void CardGui::AlternateRender(MTGCard * card, const Pos& pos)
{
    // Draw the "unknown" card model
    JRenderer * renderer = JRenderer::GetInstance();
    JQuadPtr q;
    MTGCardInstance * thiscard = dynamic_cast<MTGCardInstance*> (card);
    int zpos = 0;
    float x = pos.actX;
   
    vector<ModRulesBackGroundCardGuiItem *>items = gModRules.cardgui.background;
    ModRulesBackGroundCardGuiItem * item;
    int numItems = (int)items.size();
    if (card->data->countColors() > 1)
    {
         item = items[numItems-1];
    }
    else
    {
        item = items[card->data->getColor()];
    }
    
    q = WResourceManager::Instance()->RetrieveTempQuad(item->mDisplayImg,TEXTURE_SUB_5551);

    items.clear();
    if (q.get() && q->mTex)
    {
        if(thiscard && thiscard->getObserver())
        {
            zpos = thiscard->zpos;
        }

        q->SetHotSpot(static_cast<float> (q->mTex->mWidth / 2), static_cast<float> (q->mTex->mHeight / 2));

        float scale = pos.actZ * 250 / q->mHeight;
        q->SetColor(ARGB((int)pos.actA,255,255,255));
        //new border
        renderer->FillRoundRect(pos.actX - (scale * q->mWidth / 2)-5.8f,pos.actY - (scale * q->mHeight / 2)-5.8f, (scale * q->mWidth)-0.02f, (scale * q->mHeight)-0.02f, 5.8f,ARGB(255,5,5,5));
        renderer->DrawRoundRect(pos.actX - (scale * q->mWidth / 2)-5.8f,pos.actY - (scale * q->mHeight / 2)-5.8f, (scale * q->mWidth)-0.02f, (scale * q->mHeight)-0.02f, 5.8f,ARGB(50,240,240,240));
        //end
        renderer->RenderQuad(q.get(), x, pos.actY, pos.actT, scale, scale);
    }

    vector<ModRulesRenderCardGuiItem *>Carditems = gModRules.cardgui.renderbig;
    
    WFont * font = WResourceManager::Instance()->GetWFont(Fonts::MAGIC_FONT);
    float backup_scale = font->GetScale();
    font->SetColor(ARGB((int)pos.actA, 0, 0, 0));
    string sFormattedData = "";
    
    for( size_t i =0 ; i < Carditems.size(); i ++)
    {
        ModRulesRenderCardGuiItem * Carditem = Carditems[i];
        if (Carditem->mFilter.length() == 0 || FilterCard(card,Carditem->mFilter.c_str()))
        {

           if (Carditem->mFont) 
            {
                font->SetColor(Carditem->mFontColor);
                font->SetScale(((float)Carditem->mFontSize / 100) * pos.actZ);
                
            }
            else
            {
                font->SetColor(ARGB((int)pos.actA, 0, 0, 0));
                font->SetScale(kWidthScaleFactor * pos.actZ);

            }
            
            if (Carditem->mName == "description")
            {

                const vector<string>& txt = readingText(card);

                unsigned i = 0;
                unsigned h = neofont ? 14 : 11;
                for (std::vector<string>::const_iterator it = txt.begin(); it != txt.end(); ++it, ++i)
                    drawRules(font, _(*it), x + (Carditem->mPosX - BigWidth / 2) * pos.actZ, pos.actY + (-BigHeight / 2 + Carditem->mPosY + h * i) * pos.actZ, (int) pos.actA);
            }
            else if (Carditem->mName == "mana")
            {
                // Mana
                // Need Create a realy generic struct for mana render
                ManaCost* manacost = card->data->getManaCost();
                ManaCostHybrid* h;
                ExtraCost* e;
                unsigned int j = 0;
                unsigned int z = 0;
                unsigned char t = (JGE::GetInstance()->GetTime() / 3) & 0xFF;
                unsigned char v = t + 127;
                float yOffset = (float)Carditem->mPosY;
                
                JQuadPtr quad = WResourceManager::Instance()->RetrieveQuad("menuicons.png", 0, 0, 0, 0, "", RETRIEVE_NORMAL, TEXTURE_SUB_5551, 1);
                if (quad.get())
                    if (quad->mHeight >= 78)
                    while ((e = manacost->getExtraCost(z)))
                    {
                            if(e->mCostRenderString == "Phyrexian Mana")
                            {
                                float _color = (float)card->data->getColor() -1;
                                JQuadPtr ExtraManas = WResourceManager::Instance()->RetrieveQuad("menuicons.png", 2 + _color * 36, 76, 32, 32, "c_extra", RETRIEVE_MANAGE);
                                ExtraManas->SetHotSpot(16, 16);
                                renderer->RenderQuad(ExtraManas.get(), x + (-12 * j + Carditem->mPosX) * pos.actZ, pos.actY + (yOffset) * pos.actZ, 0, 0.4f
                                * pos.actZ, 0.4f * pos.actZ);
                            }
                   
                        ++j;
                        ++z;
                    }
               
                z=0;
                while ((h = manacost->getHybridCost(z)))
                {
                    float scale = pos.actZ * 0.05f * cosf(2 * M_PI * ((float) t) / 256.0f);

                    if (scale < 0)
                    {
                        renderer->RenderQuad(manaIcons[h->color1].get(), x + (-12 * j + Carditem->mPosX + 3 * SineHelperFunction((float) t)) * pos.actZ,
                            pos.actY + (yOffset + 3 * CosineHelperFunction((float) t)) * pos.actZ, 0, 0.4f + scale, 0.4f
                            + scale);
                        renderer->RenderQuad(manaIcons[h->color2].get(), x + (-12 * j + Carditem->mPosX + 3 * SineHelperFunction((float) v)) * pos.actZ,
                            pos.actY + (yOffset + 3 * CosineHelperFunction((float) v)) * pos.actZ, 0, 0.4f - scale, 0.4f
                            - scale);
                    }
                    else
                    {
                        renderer->RenderQuad(manaIcons[h->color2].get(), x + (-12 * j + Carditem->mPosX + 3 * SineHelperFunction((float) v)) * pos.actZ,
                            pos.actY + (yOffset + 3 * CosineHelperFunction((float) v)) * pos.actZ, 0, 0.4f - scale, 0.4f
                            - scale);
                        renderer->RenderQuad(manaIcons[h->color1].get(), x + (-12 * j + Carditem->mPosX + 3 * SineHelperFunction((float) t)) * pos.actZ,
                            pos.actY + (yOffset + 3 * CosineHelperFunction((float) t)) * pos.actZ, 0, 0.4f + scale, 0.4f
                            + scale);
                    }
                    ++j;
                    ++z;
                }
                for (int i = Constants::NB_Colors - 2; i >= 1; --i)
                {
                     int cost;
                    for (cost = manacost->getCost(i); cost > 0; --cost)
                    {
                        renderer->RenderQuad(manaIcons[i].get(), x + (-12 * j + Carditem->mPosX) * pos.actZ, pos.actY + (yOffset) * pos.actZ, 0, 0.4f
                            * pos.actZ, 0.4f * pos.actZ);
                        ++j;
                    }
                    
                }
                // Colorless mana
                if (int cost = manacost->getCost(0))
                {
                    char buffer[10];
                    sprintf(buffer, "%d", cost);
                    drawWrittenSymbol(font, buffer, 0, x + (-12 * j + Carditem->mPosX) * pos.actZ, pos.actY + yOffset * pos.actZ, 0.4f * pos.actZ, (int) pos.actA);
                    ++j;
                }
                //Has X?
                if (manacost->hasX())
                {
                    char buffer[10];
                    sprintf(buffer, "X");
                    drawWrittenSymbol(font, buffer, 0, x + (-12 * j + Carditem->mPosX) * pos.actZ, pos.actY + yOffset * pos.actZ, 0.4f * pos.actZ, (int) pos.actA);
                }
    
            }
            else if (Carditem->mName == "icon")
            {
                float yOffseticon = (float)Carditem->mPosY;
                JQuadPtr ExtraIcons = WResourceManager::Instance()->RetrieveQuad(Carditem->mFileName.c_str(), 2 + (float)(Carditem->mIconPosX - 1) * 36, (float)(Carditem->mIconPosY -1) * 38 , 32, 32, "", RETRIEVE_MANAGE);
                ExtraIcons->SetHotSpot(16,16);
                renderer->RenderQuad(ExtraIcons.get(), x + (Carditem->mPosX) * pos.actZ, pos.actY + (yOffseticon) * pos.actZ, 0, (float)Carditem->mSizeIcon * 0.4f
                * pos.actZ, (float)Carditem->mSizeIcon* 0.4f * pos.actZ);

            }
            else 
            {
                string formattedfield = Carditem->mFormattedData;
                size_t found = Carditem->mName.find("title"); // Write the title
                if (found != string::npos)
                {
                    stringstream st;
                    st << _(card->data->name);
                    formattedfield = FormattedData(formattedfield, "title", st.str());
                
                }

                found = Carditem->mName.find("cardid"); // Write the cardid
                if (found != string::npos)
                {
                    stringstream st;
                    st << "id:" << card->getMTGId() << " zpos:" << zpos;
                    formattedfield = FormattedData(formattedfield, "mtgid", st.str());
                }

                found = Carditem->mName.find("power"); // Write the strength
                if (found != string::npos)
                {
                    stringstream st;
                    st << card->data->power;
                    formattedfield = FormattedData(formattedfield, "power", st.str());
                }
                found = Carditem->mName.find("life"); // Write the toughness
                if (found != string::npos)
                {
                    stringstream st;
                    st << card->data->toughness;
                    formattedfield = FormattedData(formattedfield, "life", st.str());

                }

                found = Carditem->mName.find("types"); //types
                if (found != string::npos)
                {
                    string s = "";
                    if (card->data->basicAbilities[(int)Constants::CHANGELING])
                    {
                        // this avoids drawing the list of subtypes on changeling cards.
                        if (card->data->types.size()){
                            s = _(MTGAllCards::findType(card->data->types[0])) + _(" - Shapeshifter");
                        } else {
                            s = _("Shapeshifter");
                        }
                    } else {
                        for (unsigned int i = 0; i < card->data->types.size() - 1; i++)
                        {
                            s += _(MTGAllCards::findType(card->data->types[i]));
                            if (card->data->types[i] == Subtypes::TYPE_CREATURE || card->data->types[i] == Subtypes::TYPE_LAND)
                                s += _(" - ");
                            else
                                s += _(" ");
                        }
                        s += _(MTGAllCards::findType(card->data->types[card->data->types.size()-1]));
                    }
                    if (!card->data->types.size()){
                        DebugTrace("Typeless card: " << setlist[card->setId].c_str() << card->data->getName() << card->getId());
                    }
                    formattedfield = FormattedData(formattedfield, "types", s);
                }

                found = Carditem->mName.find("rarity");
                if (found != string::npos)
                {
                    
                    string sRarity;
                    switch(card->getRarity())
                    {
                    case Constants::RARITY_M:
                        sRarity =_("Mythic");
                        break;
                    case Constants::RARITY_R:
                        sRarity =_("Rare");
                        break;
                    case Constants::RARITY_U:
                        sRarity =_("Uncommon");
                        break;
                    case Constants::RARITY_C:
                        sRarity =_("Common");
                        break;
                    case Constants::RARITY_L:
                        sRarity =_("Land");
                        break;
                    case Constants::RARITY_T:
                        sRarity =_("Token");
                        break;
                    default:
                    case Constants::RARITY_S:
                        sRarity =_("Special");
                        break;
                    }
                    formattedfield = FormattedData(formattedfield, "rarity", sRarity);
                }

                 found = Carditem->mName.find("expansion");
                if (found != string::npos)
                {
                    formattedfield = FormattedData(formattedfield, "expansion", setlist[card->setId].c_str());
                }

                if (!Carditem->mFont) 
                {          
                    float w = font->GetStringWidth(formattedfield.c_str()) * kWidthScaleFactor * pos.actZ;
                    if (w > BigWidth - 30)
                        font->SetScale((BigWidth - 30) / w);
                }
                font->DrawString(formattedfield.c_str(), x + (Carditem->mPosX  - BigWidth / 2) * pos.actZ, pos.actY + (Carditem->mPosY - BigHeight / 2) * pos.actZ);
            
            }
         
        }
    }


    
    font->SetScale(backup_scale);

    RenderCountersBig(card, pos, DrawMode::kText);
}

void CardGui::TinyCropRender(MTGCard * card, const Pos& pos, JQuad * quad)
{
    if (!quad)
        return;

    JRenderer * renderer = JRenderer::GetInstance();
    JQuadPtr q;

    float x = pos.actX;
    float displayScale = 250 / BigHeight;
   
    vector<ModRulesBackGroundCardGuiItem *>items = gModRules.cardgui.background;
    ModRulesBackGroundCardGuiItem * item;
    int numItems = (int)items.size();
    if (card->data->countColors() > 1)
    {
         item = items[numItems-1];
    }
    else
    {
        item = items[card->data->getColor()];
    }
    
    q = WResourceManager::Instance()->RetrieveTempQuad(item->mDisplayImg,TEXTURE_SUB_5551);
    items.clear();
    if (q.get() && q->mTex)
    {
        q->SetHotSpot(static_cast<float> (q->mTex->mWidth / 2), static_cast<float> (q->mTex->mHeight / 2));

        float scale = pos.actZ * displayScale * BigHeight / q->mHeight;
        q->SetColor(ARGB((int)pos.actA,255,255,255));
        renderer->RenderQuad(q.get(), x, pos.actY, pos.actT, scale, scale);
    }
    
    std::vector<string> txt = card->data->getFormattedText();
    size_t nbTextLines = txt.size();

    //Render the image on top of that
    quad->SetColor(ARGB((int)pos.actA,255,255,255));
    float imgScale = pos.actZ * (displayScale * (BigWidth - 15)) / quad->mWidth;
    float imgY = pos.actY - (20 * imgScale);
    if (nbTextLines > 6)
    {
        imgY -= 10 * imgScale;
        imgScale *= 0.75;
    }
    renderer->RenderQuad(quad, x, imgY, pos.actT, imgScale, imgScale);



    vector<ModRulesRenderCardGuiItem *>Carditems = gModRules.cardgui.rendertinycrop;
    
    WFont * font = WResourceManager::Instance()->GetWFont(Fonts::MAGIC_FONT);
    float backup_scale = font->GetScale();
    string sFormattedData = "";
    for( size_t i =0 ; i < Carditems.size(); i ++)
    {
        ModRulesRenderCardGuiItem * Carditem = Carditems[i];
        if (Carditem->mFilter.length() == 0 || FilterCard(card,Carditem->mFilter.c_str()))
        {

           if (Carditem->mFont) 
            {
                font->SetColor(Carditem->mFontColor);
                font->SetScale(((float)Carditem->mFontSize / 100) * pos.actZ);
                    
            }
            else
            {
                font->SetColor(ARGB((int)pos.actA, 0, 0, 0));
                font->SetScale(kWidthScaleFactor * pos.actZ);

            }
            
            if (Carditem->mName == "description")
            {

                std::vector<string> txt = card->data->getFormattedText();
                float imgBottom = imgY + (imgScale * quad->mHeight / 2);

                unsigned i = 0;
                unsigned h = neofont ? 14 : 11;
                for (std::vector<string>::const_iterator it = txt.begin(); it != txt.end(); ++it, ++i)
                    drawRules(font, *it, x + (Carditem->mPosX - BigWidth / 2) * pos.actZ, imgBottom + (Carditem->mPosY + h * i) * pos.actZ, (int) pos.actA);
            }
            else if (Carditem->mName == "mana")
            {
                // Mana
                // Need Create a realy generic struct for mana render
                ManaCost* manacost = card->data->getManaCost();
                ManaCostHybrid* h;
                ExtraCost* e;
                unsigned int j = 0;
                unsigned int z = 0;
                unsigned char t = (JGE::GetInstance()->GetTime() / 3) & 0xFF;
                unsigned char v = t + 127;
                float yOffset = (float)Carditem->mPosY;
                
                JQuadPtr quad = WResourceManager::Instance()->RetrieveQuad("menuicons.png", 0, 0, 0, 0, "", RETRIEVE_NORMAL, TEXTURE_SUB_5551, 1);
                if (quad.get())
                    if (quad->mHeight >= 78)
                    while ((e = manacost->getExtraCost(z)))
                    {
                            if(e->mCostRenderString == "Phyrexian Mana")
                            {
                                float _color = (float)card->data->getColor() -1;
                                JQuadPtr ExtraManas = WResourceManager::Instance()->RetrieveQuad("menuicons.png", 2 + _color * 36, 76, 32, 32, "c_extra", RETRIEVE_MANAGE);
                                ExtraManas->SetHotSpot(16, 16);
                                renderer->RenderQuad(ExtraManas.get(), x + (-12 * j + Carditem->mPosX) * pos.actZ, pos.actY + (yOffset) * pos.actZ, 0, 0.4f
                                * pos.actZ, 0.4f * pos.actZ);
                            }
                   
                        ++j;
                        ++z;
                    }
               
                z=0;
                while ((h = manacost->getHybridCost(z)))
                {
                    float scale = pos.actZ * 0.05f * cosf(2 * M_PI * ((float) t) / 256.0f);

                    if (scale < 0)
                    {
                        renderer->RenderQuad(manaIcons[h->color1].get(), x + (-12 * j + Carditem->mPosX + 3 * SineHelperFunction((float) t)) * pos.actZ,
                            pos.actY + (yOffset + 3 * CosineHelperFunction((float) t)) * pos.actZ, 0, 0.4f + scale, 0.4f
                            + scale);
                        renderer->RenderQuad(manaIcons[h->color2].get(), x + (-12 * j + Carditem->mPosX + 3 * SineHelperFunction((float) v)) * pos.actZ,
                            pos.actY + (yOffset + 3 * CosineHelperFunction((float) v)) * pos.actZ, 0, 0.4f - scale, 0.4f
                            - scale);
                    }
                    else
                    {
                        renderer->RenderQuad(manaIcons[h->color2].get(), x + (-12 * j + Carditem->mPosX + 3 * SineHelperFunction((float) v)) * pos.actZ,
                            pos.actY + (yOffset + 3 * CosineHelperFunction((float) v)) * pos.actZ, 0, 0.4f - scale, 0.4f
                            - scale);
                        renderer->RenderQuad(manaIcons[h->color1].get(), x + (-12 * j + Carditem->mPosX + 3 * SineHelperFunction((float) t)) * pos.actZ,
                            pos.actY + (yOffset + 3 * CosineHelperFunction((float) t)) * pos.actZ, 0, 0.4f + scale, 0.4f
                            + scale);
                    }
                    ++j;
                    ++z;
                }
                for (int i = Constants::NB_Colors - 2; i >= 1; --i)
                {
                     int cost;
                    for (cost = manacost->getCost(i); cost > 0; --cost)
                    {
                        renderer->RenderQuad(manaIcons[i].get(), x + (-12 * j + Carditem->mPosX) * pos.actZ, pos.actY + (yOffset) * pos.actZ, 0, 0.4f
                            * pos.actZ, 0.4f * pos.actZ);
                        ++j;
                    }
                    
                }
                // Colorless mana
                if (int cost = manacost->getCost(0))
                {
                    char buffer[10];
                    sprintf(buffer, "%d", cost);
                    drawWrittenSymbol(font, buffer, 0, x + (-12 * j + Carditem->mPosX) * pos.actZ, pos.actY + yOffset * pos.actZ, 0.4f * pos.actZ, (int) pos.actA);
                    ++j;
                }
                //Has X?
                if (manacost->hasX())
                {
                    char buffer[10];
                    sprintf(buffer, "X");
                    drawWrittenSymbol(font, buffer, 0, x + (-12 * j + Carditem->mPosX) * pos.actZ, pos.actY + yOffset * pos.actZ, 0.4f * pos.actZ, (int) pos.actA);
                }
    
            }
            else if (Carditem->mName == "icon")
            {
                float yOffseticon = (float)Carditem->mPosY;
                JQuadPtr ExtraIcons = WResourceManager::Instance()->RetrieveQuad(Carditem->mFileName.c_str(), 2 + (float)(Carditem->mIconPosX - 1) * 36, (float)(Carditem->mIconPosY -1) * 38 , 32, 32, "", RETRIEVE_MANAGE);
                ExtraIcons->SetHotSpot(16,16);
                renderer->RenderQuad(ExtraIcons.get(), x + (Carditem->mPosX) * pos.actZ, pos.actY + (yOffseticon) * pos.actZ, 0, (float)Carditem->mSizeIcon * 0.4f
                * pos.actZ, (float)Carditem->mSizeIcon* 0.4f * pos.actZ);

            }
            else 
            {
                string formattedfield = Carditem->mFormattedData;
                size_t found = Carditem->mName.find("title"); // Write the title
                if (found != string::npos)
                {
                    stringstream st;
                    st << card->data->name;
                    formattedfield = FormattedData(formattedfield, "title", st.str());
                
                }

                found = Carditem->mName.find("power"); // Write the strength
                if (found != string::npos)
                {
                    stringstream st;
                    st << card->data->power;
                    formattedfield = FormattedData(formattedfield, "power", st.str());
                }
                found = Carditem->mName.find("life"); // Write the toughness
                if (found != string::npos)
                {
                    stringstream st;
                    st << card->data->toughness;
                    formattedfield = FormattedData(formattedfield, "life", st.str());

                }

                found = Carditem->mName.find("types"); //types
                if (found != string::npos)
                {
                    string s = "";
                    if (card->data->basicAbilities[(int)Constants::CHANGELING])
                    {
                        // this avoids drawing the list of subtypes on changeling cards.
                        if (card->data->types.size()){
                            s = _(MTGAllCards::findType(card->data->types[0])) + _(" - Shapeshifter");
                        } else {
                            s = _("Shapeshifter");
                        }
                    } else {
                        for (unsigned int i = 0; i < card->data->types.size() - 1; i++)
                        {
                            s += _(MTGAllCards::findType(card->data->types[i]));
                            if (card->data->types[i] == Subtypes::TYPE_CREATURE || card->data->types[i] == Subtypes::TYPE_LAND)
                                s += _(" - ");
                            else
                                s += _(" ");
                        }
                        s += _(MTGAllCards::findType(card->data->types[card->data->types.size()-1]));
                    }
                    if (!card->data->types.size()){
                        DebugTrace("Typeless card: " << setlist[card->setId].c_str() << card->data->getName() << card->getId());
                    }
                    formattedfield = FormattedData(formattedfield, "types", s);
                }

                found = Carditem->mName.find("rarity");
                if (found != string::npos)
                {
                    
                    string sRarity;
                    switch(card->getRarity())
                    {
                    case Constants::RARITY_M:
                        sRarity ="Mythic";
                        break;
                    case Constants::RARITY_R:
                        sRarity ="Rare";
                        break;
                    case Constants::RARITY_U:
                        sRarity ="Uncommon";
                        break;
                    case Constants::RARITY_C:
                        sRarity ="Common";
                        break;
                    case Constants::RARITY_L:
                        sRarity =_("Land");
                        break;
                    case Constants::RARITY_T:
                        sRarity ="Token";
                        break;
                    default:
                    case Constants::RARITY_S:
                        sRarity ="Special";
                        break;
                    }
                    formattedfield = FormattedData(formattedfield, "rarity", sRarity);
                }

                 found = Carditem->mName.find("expansion");
                if (found != string::npos)
                {
                    formattedfield = FormattedData(formattedfield, "expansion", setlist[card->setId].c_str());
                }

                if (!Carditem->mFont) 
                {          
                    float w = font->GetStringWidth(formattedfield.c_str()) * kWidthScaleFactor * pos.actZ;
                    if (w > BigWidth - 30)
                        font->SetScale((BigWidth - 30) / w);
                }
                font->DrawString(formattedfield.c_str(), x + (Carditem->mPosX  - BigWidth / 2) * pos.actZ, pos.actY + (Carditem->mPosY - BigHeight / 2) * pos.actZ);
            
            }
         
        }
    }


    
    font->SetScale(backup_scale);

    RenderCountersBig(card, pos);
}

//Renders a big card on screen. Defaults to the "alternate" rendering if no image is found
void CardGui::RenderBig(MTGCard* card, const Pos& pos, bool thumb, bool noborder, bool gdv, bool foil)
{
    JRenderer * renderer = JRenderer::GetInstance();
    //GameObserver * game = GameObserver::GetInstance();
    //if((MTGCard*)game->mLayers->actionLayer()->currentActionCard != NULL)
    //    card = (MTGCard*)game->mLayers->actionLayer()->currentActionCard;
    //i want this but ai targets cards so quickly that it can crash the game.
    float x = pos.actX;
    JQuadPtr alphabeta = WResourceManager::Instance()->RetrieveTempQuad("alphabeta.png");
    MTGCardInstance * kcard =  dynamic_cast<MTGCardInstance*>(card);
    GameObserver * game = NULL;
    //TargetChooser * tc = NULL;
    bool myA = true;
    if(kcard)
    {
        game = kcard->getObserver();
        if(game)
        {
            if(kcard->has(Constants::NECROED))
                myA = false;
            else
                myA = true;
        }
    }
    const bool rich = (foil || (kcard && hasDuelFoil(kcard, game))) && !options[Options::NOFOILEFFECTS].number;
    const int ink = rich ? TEXTURE_SUB_FOIL : CACHE_NORMAL;
    JQuadPtr quad = WResourceManager::Instance()->RetrieveCard(card, thumb ? RETRIEVE_THUMB : RETRIEVE_NORMAL, ink);
    if(kcard && !kcard->isToken && kcard->name != kcard->model->data->name)
    {
        MTGCard * fcard = MTGCollection()->getCardByName(kcard->name);
        quad = WResourceManager::Instance()->RetrieveCard(fcard, RETRIEVE_NORMAL, ink);
    }
    if (kcard && kcard->hasCopiedToken && !quad.get())
    {
        MTGCard * tcard = MTGCollection()->getCardById(abs(kcard->copiedID));
        quad = thumb ? WResourceManager::Instance()->RetrieveCardToken(tcard, RETRIEVE_THUMB, 1, abs(kcard->copiedID))
                     : WResourceManager::Instance()->RetrieveCardToken(tcard, RETRIEVE_NORMAL, 1, abs(kcard->copiedID));
    }
#if defined (PSP)
    //While the picture is loaded there is the back of a card. The small picture is better, if it is in memory
    const JQuadPtr back = WResourceManager::Instance()->GetQuad(kGenericCardID);
    bool waiting = !thumb && quad.get() && back.get() && quad->mTex == back->mTex;
    if (waiting && (!kcard || kcard->name == kcard->model->data->name))
    {
        JQuadPtr small = WResourceManager::Instance()->RetrieveCard(card, RETRIEVE_EXISTING, TEXTURE_SUB_THUMB | ink);
        if (!small.get() && ink) small = WResourceManager::Instance()->RetrieveCard(card, RETRIEVE_EXISTING, TEXTURE_SUB_THUMB);
        if (small.get())
        {
            quad = small;
            waiting = false;
        }
    }
#else
    const bool waiting = false;
#endif
    if (quad.get() && myA)
    {
        if (quad->mHeight < quad->mWidth)
        {
            return TinyCropRender(card, pos, quad.get());
        }
        quad->SetColor(ARGB(255,255,255,255));
        float scale = pos.actZ * 250.f / quad->mHeight;
        //init setname
        string cardsetname = setlist[card->setId].c_str();
        /*if(!noborder)
        {
            if(cardsetname == "2ED"||cardsetname == "RV"||cardsetname == "4ED"||cardsetname == "5ED"||cardsetname == "6ED"||cardsetname == "7ED"||cardsetname == "8ED"||cardsetname == "9ED"||cardsetname == "S00"||cardsetname == "S99"||cardsetname == "PTK"||cardsetname == "BTD"||cardsetname == "ATH"||cardsetname == "BRB"||cardsetname == "CHR"||cardsetname == "DM")
            {//Draw white border
                renderer->FillRoundRect((pos.actX - (pos.actZ * 84.f))-11.5f,(pos.actY - (pos.actZ * 119.7f))-14.f,pos.actZ * 168.f + 6.5f,pos.actZ * 239.4f + 12.f,8.f,ARGB(255,248,248,255));
                renderer->DrawRoundRect((pos.actX - (pos.actZ * 84.f))-11.5f,(pos.actY - (pos.actZ * 119.7f))-14.f,pos.actZ * 168.f + 6.5f,pos.actZ * 239.4f + 12.f,8.f,ARGB(150,20,20,20));
            }
            else
            {
                if(cardsetname == "LEA")
                {//BETA HAS REGULAR BORDER
                    //Draw more rounder black border
                    renderer->FillRoundRect((pos.actX - (pos.actZ * 84.f))-10.f,(pos.actY - (pos.actZ * 119.7f))-14.f,pos.actZ * 168.f - 0.5f,pos.actZ * 239.4f + 8.f,10.f,ARGB(255,5,5,5));
                    renderer->DrawRoundRect((pos.actX - (pos.actZ * 84.f))-10.f,(pos.actY - (pos.actZ * 119.7f))-14.f,pos.actZ * 168.f - 0.5f,pos.actZ * 239.4f + 8.f,10.f,ARGB(50,240,240,240));
                }
                else
                {//draw black border
                    renderer->FillRoundRect((pos.actX - (pos.actZ * 84.f))-11.5f,(pos.actY - (pos.actZ * 119.7f))-14.f,pos.actZ * 168.f + 6.5f,pos.actZ * 239.4f + 12.f,8.f,ARGB(255,5,5,5));
                    renderer->DrawRoundRect((pos.actX - (pos.actZ * 84.f))-11.5f,(pos.actY - (pos.actZ * 119.7f))-14.f,pos.actZ * 168.f + 6.5f,pos.actZ * 239.4f + 12.f,8.f,ARGB(50,240,240,240));
                }
            }
        }*///disabled this for universal border across game, deck editor, etc...
        //universal border
        if(options[Options::SHOWBORDER].number)
        {
            if((cardsetname == "2ED"||cardsetname == "RV"||cardsetname == "4ED"||cardsetname == "5ED"||cardsetname == "6ED"||cardsetname == "7ED"||cardsetname == "8ED"||cardsetname == "9ED"||cardsetname == "S00"||cardsetname == "S99"||cardsetname == "PTK"||cardsetname == "BTD"||cardsetname == "ATH"||cardsetname == "BRB"||cardsetname == "CHR"||cardsetname == "DM")
                && !options[Options::BLKBORDER].number)
            {//white border
                renderer->FillRoundRect(pos.actX - (scale * quad->mWidth / 2)-6.f,pos.actY - (scale * quad->mHeight / 2)-5.8f, (scale * quad->mWidth)-0.02f, (scale * quad->mHeight)-0.02f, 5.8f,ARGB(255,248,248,255));
                renderer->DrawRoundRect(pos.actX - (scale * quad->mWidth / 2)-6.f,pos.actY - (scale * quad->mHeight / 2)-5.8f, (scale * quad->mWidth)-0.02f, (scale * quad->mHeight)-0.02f, 5.8f,ARGB(150,20,20,20));
            }
            else
            {//black border
                renderer->FillRoundRect(pos.actX - (scale * quad->mWidth / 2)-6.f,pos.actY - (scale * quad->mHeight / 2)-5.8f, (scale * quad->mWidth)-0.02f, (scale * quad->mHeight)-0.02f, 5.8f,ARGB(255,5,5,5));
                renderer->DrawRoundRect(pos.actX - (scale * quad->mWidth / 2)-6.f,pos.actY - (scale * quad->mHeight / 2)-5.8f, (scale * quad->mWidth)-0.02f, (scale * quad->mHeight)-0.02f, 5.8f,ARGB(50,240,240,240));
            }
            //end new border
            //draw inner border
            if(cardsetname == "LEA"||cardsetname == "LEB")
            {
                if(alphabeta.get())
                {
                    alphabeta->SetHotSpot(static_cast<float> (alphabeta->mWidth / 2), static_cast<float> (alphabeta->mHeight / 2));
                    float myscale = pos.actZ * 255 / alphabeta->mHeight;
                    alphabeta->SetColor(ARGB((int)pos.actA,255,255,255));
                    renderer->RenderQuad(alphabeta.get(), x, pos.actY+0.2f, pos.actT, myscale, myscale);
                }
            }
        }
        float modxscale = (cardsetname =="UNH")?0.015f:0.0f;
        float modyscale = (cardsetname =="UNH")?0.010f:0.0f;
        float gdvadd = gdv?0.008f:0.0f;//scale add grid deck view
        const float sx = scale - 0.005f + modxscale + gdvadd;
        const float sy = scale - 0.005f + modyscale + gdvadd;
        renderer->RenderQuad(quad.get(), x, pos.actY, pos.actT, sx, sy);
        if (rich && !waiting)
            DrawFoil(quad.get(), x, pos.actY, pos.actT, sx, sy);

        RenderCountersBig(card, pos);
        return;
    }

    //DebugTrace("Unable to fetch image: " << card->getImageName());

    // If we come here, we do not have the picture.
    if(myA)
        AlternateRender(card, pos);
}

string CardGui::FormattedData(string data, string replace, string value)
{
    size_t found = data.find(replace.c_str());
    if (found != string::npos)
    {
        size_t len = replace.length();
        string teste = data.replace(found,len,value);
        return teste;
    }
    else
    {
        return value;
    }

}

bool CardGui::FilterCard(MTGCard * _card,string filter)
{
    CardDescriptor  cd;
    MTGCardInstance * card = (MTGCardInstance*) _card->data;
    cd.init();
    cd.mode = CardDescriptor::CD_OR;
    while (filter.size())
    {
        
        string typeName;
        //Advanced cards caracteristics ?
         size_t found = filter.find("[");
        if (found != string::npos)
        {
            int nbminuses = 0;
            int end = filter.find("]");
            string attributes = filter.substr(found + 1, end - found - 1);
            
            while (attributes.size())
            {
                size_t found2 = attributes.find(";");
                size_t foundAnd = attributes.find("&");
                string attribute;
                if (found2 != string::npos)
                {
                    cd.mode = CardDescriptor::CD_OR;
                    attribute = attributes.substr(0, found2);
                    attributes = attributes.substr(found2 + 1);
                }
                else if (foundAnd != string::npos)
                {
                    cd.mode = CardDescriptor::CD_AND;
                    attribute = attributes.substr(0, foundAnd);
                    attributes = attributes.substr(foundAnd + 1);
                }
                else
                {
                    attribute = attributes;
                    attributes = "";
                }
                int minus = 0;
                if (attribute[0] == '-')
                {
                    minus = 1;
                    nbminuses++;
                    attribute = attribute.substr(1);
                }
                int comparisonMode = COMPARISON_NONE;
                int comparisonCriterion = 0;
                if (attribute.size() > 1)
                {
                    size_t operatorPosition = attribute.find("=", 1);
                    if (operatorPosition != string::npos)
                    {
                        string numberCD = attribute.substr(operatorPosition + 1, attribute.size() - operatorPosition - 1);
                        
                        switch (attribute[operatorPosition - 1])
                        {
                        case '<':
                            if (minus)
                            {
                                comparisonMode = COMPARISON_GREATER;
                            }
                            else
                            {
                                comparisonMode = COMPARISON_AT_MOST;
                            }
                            operatorPosition--;
                            break;
                        case '>':
                            if (minus)
                            {
                                comparisonMode = COMPARISON_LESS;
                            }
                            else
                            {
                                comparisonMode = COMPARISON_AT_LEAST;
                            }
                            operatorPosition--;
                            break;
                        default:
                            if (minus)
                            {
                                comparisonMode = COMPARISON_UNEQUAL;
                            }
                            else
                            {
                                comparisonMode = COMPARISON_EQUAL;
                            }
                        }
                        attribute = attribute.substr(0, operatorPosition);
                    }
                }

                //Attacker
                if (attribute.find("attacking") != string::npos)
                {
                    if (minus)
                    {
                        cd.attacker = -1;
                    }
                    else
                    {
                        cd.attacker = 1;
                    }
                }
                //Blocker
                else if (attribute.find("blocking") != string::npos)
                {
                    if (minus)
                    {
                        cd.defenser = &MTGCardInstance::NoCard;
                    }
                    else
                    {
                        cd.defenser = &MTGCardInstance::AnyCard;
                    }
                }
                //Tapped, untapped
                else if (attribute.find("tapped") != string::npos)
                {
                    if (minus)
                    {
                        cd.unsecureSetTapped(-1);
                    }
                    else
                    {
                        cd.unsecureSetTapped(1);
                    }
                }
                //Has been foretold
                else if (attribute.find("foretold") != string::npos)
                {
                    cd.foretellTurn = comparisonCriterion;
                    cd.foretoldComparisonMode = comparisonMode;
                }
                //Has been kicked
                else if (attribute.find("kicked") != string::npos)
                {
                    cd.kicked = comparisonCriterion;
                    cd.kickedComparisonMode = comparisonMode;
                }
                //Has kicker cost
                else if (attribute.find("haskicker") != string::npos)
                {
                    if (minus)
                    {
                        cd.unsecureSetHasKickerCost(-1);
                    }
                    else
                    {
                        cd.unsecureSetHasKickerCost(1);
                    }
                }
                //Has convoke cost
                else if (attribute.find("hasconvoke") != string::npos)
                {
                    if (minus)
                    {
                        cd.unsecureSetHasConvokeCost(-1);
                    }
                    else
                    {
                        cd.unsecureSetHasConvokeCost(1);
                    }
                }
                //Has flashback cost
                else if (attribute.find("hasflashback") != string::npos)
                {
                    if (minus)
                    {
                        cd.unsecureSetHasFlashbackCost(-1);
                    }
                    else
                    {
                        cd.unsecureSetHasFlashbackCost(1);
                    }
                }
                //Has backside
                else if (attribute.find("hasbackside") != string::npos)
                {
                    if (minus)
                    {
                        cd.unsecureSetHasBackSide(-1);
                    }
                    else
                    {
                        cd.unsecureSetHasBackSide(1);
                    }
                }
                //Is modified
                else if (attribute.find("modified") != string::npos)
                {
                    if (minus)
                    {
                        cd.unsecureSetModified(-1);
                    }
                    else
                    {
                        cd.unsecureSetModified(1);
                    }
                }
                //Has toxic
                else if (attribute.find("hastoxic") != string::npos)
                {
                    if (minus)
                    {
                        cd.unsecureSetHasToxic(-1);
                    }
                    else
                    {
                        cd.unsecureSetHasToxic(1);
                    }
                }
                //Has partner
                else if (attribute.find("haspartner") != string::npos)
                {
                    if (minus)
                    {
                        cd.unsecureSetHasPartner(-1);
                    }
                    else
                    {
                        cd.unsecureSetHasPartner(1);
                    }
                }
                //Is a permanent
                else if (attribute.find("permanent") != string::npos)
                {
                    if (minus)
                    {
                        cd.unsecureSetIsPermanent(-1);
                    }
                    else
                    {
                        cd.unsecureSetIsPermanent(1);
                    }
                }
                //Token
                else if (attribute.find("token") != string::npos)
                {
                    if (minus)
                    {
                        cd.isToken = -1;
                    }
                    else
                    {
                        cd.isToken = 1;
                    }
                }
                //Has been flipped
                else if (attribute.find("isflipped") != string::npos)
                {
                    if (minus)
                    {
                        cd.isFlipped = -1;
                    }
                    else
                    {
                        cd.isFlipped = 1;
                    }
                }
                //Card is commander
                else if (attribute.find("iscommander") != string::npos)
                {
                    if (minus)
                    {
                        cd.isCommander = -1;
                    }
                    else
                    {
                        cd.isCommander = 1;
                    }
                }
                //Card is Ring bearer
                else if (attribute.find("ringbearer") != string::npos)
                {
                    if (minus)
                    {
                        cd.isRingBearer = -1;
                    }
                    else
                    {
                        cd.isRingBearer = 1;
                    }
                }
                //Has x in cost
                else if (attribute.find("hasx") != string::npos)
                {
                    if (minus)
                    {
                        cd.hasXCost = -1;
                    }
                    else
                    {
                        cd.hasXCost = 1;
                    }
                }
                //has been discarded
                else if (attribute.find("discarded") != string::npos)
                {
                    if (minus)
                    {
                        cd.CDdiscarded = -1;
                    }
                    else
                    {
                        cd.CDdiscarded = 1;
                    }
                }
                //put in its zone this turn
                else if (attribute.find("fresh") != string::npos)
                {
                    if (minus)
                    {
                        cd.unsecuresetfresh(-1);
                    }
                    else
                    {
                        cd.unsecuresetfresh(1);
                    }
                }
                else if (attribute.find("recent") != string::npos)
                {
                    if (minus)
                    {
                        cd.unsecuresetrecent(-1);
                    }
                    else
                    {
                        cd.unsecuresetrecent(1);
                    }
                }
                else if (attribute.find("geared") != string::npos || attribute.find("equipped") != string::npos)
                {
                    if (minus)
                    {
                        cd.CDgeared = -1;
                    }
                    else
                    {
                        cd.CDgeared = 1;
                    }
                }
                else if (attribute.find("attached") != string::npos)
                {
                    if (minus)
                    {
                        cd.CDattached = -1;
                    }
                    else
                    {
                        cd.CDattached = 1;
                    }
                }
                //creature is a level up creature
                else if (attribute.find("leveler") != string::npos)
                {
                    if (minus)
                    {
                        cd.isLeveler = -1;
                    }
                    else
                    {
                        cd.isLeveler = 1;
                    }
                }
                //creature is enchanted
                else if (attribute.find("enchanted") != string::npos)
                {
                    if (minus)
                    {
                        cd.CDenchanted = -1;
                    }
                    else
                    {
                        cd.CDenchanted = 1;
                    }
                }
                //creature was damaged
                else if (attribute.find("damaged") != string::npos)
                {
                    if (minus)
                    {
                        cd.CDdamaged = -1;
                    }
                    else
                    {
                        cd.CDdamaged = 1;
                    }
                }
                //creature dealt damage to opponent
                else if (attribute.find("opponentdamager") != string::npos)
                {
                    if (minus)
                    {
                        cd.CDopponentDamaged = -1;
                    }
                    else
                    {
                        cd.CDopponentDamaged = 1;
                    }
                }
                //creature dealt damage to controller
                else if (attribute.find("controllerdamager") != string::npos)
                {
                    if (minus)
                    {
                        cd.CDcontrollerDamaged = -1;
                    }
                    else
                    {
                        cd.CDcontrollerDamaged = 1;
                    }
                }
                //creature dealt damage to anything
                else if (attribute.find("damager") != string::npos)
                {
                    if (minus)
                    {
                        cd.CDdamager = -1;
                    } 
                    else 
                    {
                        cd.CDdamager = 1;
                    }
                }
                else if (attribute.find("multicolor") != string::npos)
                {
                    //card is multicolored?
                    if (minus)
                    {
                        cd.setisMultiColored(-1);
                        cd.SetExclusionColor(0);//not multicolored is monocolored not colorless, use iscolorless attribute
                        cd.SetExclusionColor(6);//restriction... green, red, blue, black or white colored only
                        cd.mode = CardDescriptor::CD_OR;
                    }
                    else
                    {
                        cd.setisMultiColored(1);
                    }

                }
                else if (attribute.find("numofcols") != string::npos)
                {
                    //Number of color restrictions
                    cd.numofColors = comparisonCriterion;
                    cd.numofColorsComparisonMode = comparisonMode;
                }
                else if (attribute.find("power") != string::npos)
                {
                    //Power restrictions
                    cd.setPower(comparisonCriterion);
                    cd.powerComparisonMode = comparisonMode;
                }
                else if (attribute.find("toughness") != string::npos)
                {
                    //Toughness restrictions
                    cd.setToughness(comparisonCriterion);
                    cd.toughnessComparisonMode = comparisonMode;
                }
                else if (attribute.find("zpos") != string::npos)
                {//using > or < don't have effect unless like this: >= or <= or =
                    //zpos restrictions
                    cd.zposition = comparisonCriterion;
                    cd.zposComparisonMode = comparisonMode;
                }
                else if (attribute.find("manacost") != string::npos)
                {
                    //Manacost restrictions
                    cd.convertedManacost = comparisonCriterion;
                    cd.manacostComparisonMode = comparisonMode;
                }
                else
                {
                    int attributefound = 0;
                    ////Colors - remove Artifact and Land from the loop
                    
                    for (int cid = 1; cid < Constants::NB_Colors - 1; cid++)
                    { 
                        if (attribute.find(Constants::MTGColorStrings[cid]) != string::npos)
                        {
                            attributefound = 1;
                            if (minus)
                                cd.SetExclusionColor(cid);
                            else
                                cd.setColor(cid);
                        }
                    }
                    if (!attributefound)
                    {
                        //Abilities
                        for (int j = 0; j < Constants::NB_BASIC_ABILITIES; j++)
                        {
                            if (attribute.find(Constants::MTGBasicAbilities[j]) != string::npos)
                            {
                                attributefound = 1;
                                if (minus)
                                    cd.mAbilityExclusions.set(j);
                                else
                                    cd.basicAbilities.set(j);
                            }
                        }
                    }

                    if (!attributefound)
                    {
                        //Subtypes
                        if (minus)
                        {
                            cd.setNegativeSubtype(attribute);
                        }
                        else
                        {
                            cd.setSubtype(attribute);
                        }
                    }
                }
            }
            if (nbminuses)
                cd.mode = CardDescriptor::CD_AND;
            filter = filter.substr(0, found);
        }
        else
        {
            
            found = filter.find(",");
            
            if (found != string::npos)
            {
                cd.mode = CardDescriptor::CD_OR;
                typeName = filter.substr(0, found);
                filter = filter.substr(found + 1);
            }
            else
            {
                typeName = filter;
                filter = "";
            }
            
             cd.setSubtype(typeName);
        }

        
     } 
     if(cd.match(card)) 
         return true;
    return false;
    
}

void CardGui::RenderCountersBig(MTGCard * mtgcard, const Pos& pos, int drawMode)
{
    MTGCardInstance * card = dynamic_cast<MTGCardInstance*> (mtgcard);
    if (!card)
        return;

    int ringTemptations = 0;
    if(card->controller())
        ringTemptations = card->controller()->ringTemptations;

    if (!card->counters && !ringTemptations)
        return;
    if (!card->counters->mCount && !ringTemptations)
        return;

    // Write Named Counters
    WFont * font = WResourceManager::Instance()->GetWFont(Fonts::MAGIC_FONT);
    font->SetColor(ARGB((int)pos.actA, 0, 0, 0));
    font->SetScale(kWidthScaleFactor * pos.actZ);

    unsigned i = 0; 
    if (drawMode == DrawMode::kText)
    {
        std::vector<string> txt = card->data->getFormattedText();
        i = txt.size() + 1;
    }
    
    if (ringTemptations > 0 && card->name == "The Ring") // Added a label on Ring to show the number of temptations.
    {
        char buf[512];
        bool renderText = true;
        string gfx = "";
        if (counterGraphics.find("temptations") == counterGraphics.end())
        {
            string gfxRelativeName = "counters/";
            gfxRelativeName.append("temptations");
            gfxRelativeName.append(".png");
            string _gfx = WResourceManager::Instance()->graphicsFile(gfxRelativeName);
            if (!fileExists(_gfx.c_str()))
                _gfx = "";
            counterGraphics["temptations"] = _gfx;
        }
        gfx = counterGraphics["temptations"];
        if (gfx.size())
            renderText = false;
           
        if (renderText)
        {
            std::string s = "temptations";
            s[0] = toupper(s[0]);
            sprintf(buf, _("%s: %i").c_str(), s.c_str(), ringTemptations);
        }
        
        if (!gfx.size())
        {
            gfx = "counters/default.png";
        }
        
        float x = pos.actX + (22 - BigWidth / 2) * pos.actZ;
        float y =  pos.actY + (-BigHeight / 2 + 80 + 11 * i + 21 * 0) * pos.actZ;
        if (y > pos.actY + 105) 
        {
           y =  (-BigHeight / 2 + 80 + 11 * i) * pos.actZ + (y - 105 - 21);
           x +=  (BigWidth / 2) * pos.actZ;
        }

        if (gfx.size())
        {
            JQuadPtr q = WResourceManager::Instance()->RetrieveTempQuad(gfx);

            if (q.get() && q->mTex)
            {
                float scale = 20.f / q->mHeight;
                if (renderText)
                {
                    float scaleX = (font->GetStringWidth(buf) + 20) / q->mWidth;
                    JRenderer::GetInstance()->RenderQuad(q.get(), x, y, 0, scaleX, scale);
                }
                else
                {
                    JRenderer::GetInstance()->RenderQuad(q.get(), x + (scale * q->mWidth * 0), y, 0, scale, scale);
                }
            }
        }

        if (renderText)
        {
            font->SetColor(ARGB(255,0,0,0));
            font->DrawString(buf, x + 5, y + 5);
        }

        return; // No need to check counters on The Ring.
    }

    for (size_t t = 0; t < card->counters->counters.size(); t++)
    {
        Counter * c = card->counters->counters[t];

        if (!c || c->nb <= 0)
            continue;

        char buf[512];
        bool renderText = true;
        string gfx = "";
        //TODO cache the gfx fetch results?
        if (c->name.size()) 
        {
            if (c->nb < 6) //we only render a counter's specific quad if there are 5 counters of this type or less. Otherwise we will use the generic one
            {
                if (counterGraphics.find(c->name) == counterGraphics.end())
                {
                    string gfxRelativeName = "counters/";
                    gfxRelativeName.append(c->name);
                    gfxRelativeName.append(".png");
                    string _gfx = WResourceManager::Instance()->graphicsFile(gfxRelativeName);
                    if (!fileExists(_gfx.c_str()))
                        _gfx = "";
                    counterGraphics[c->name] = _gfx;
                }
                gfx = counterGraphics[c->name];
                if (gfx.size())
                    renderText = false;
            }

            if (renderText)
            {
                std::string s = c->name;
                s[0] = toupper(s[0]);
                sprintf(buf, _("%s: %i").c_str(), s.c_str(), c->nb);
            }
        }
        else
        {
            sprintf(buf, _("%s%i/%s%i").c_str(), ((c->power > 0) ? "+": ""), c->power * c->nb, ((c->toughness > 0) ? "+": ""),c->toughness* c->nb);
        }

        if (!gfx.size())
        {
            gfx = "counters/default.png";
        }
        
        float x = pos.actX + (22 - BigWidth / 2) * pos.actZ;
        float y =  pos.actY + (-BigHeight / 2 + 80 + 11 * i + 21 * t) * pos.actZ;
        if (y > pos.actY + 105) 
        {
           y =  (-BigHeight / 2 + 80 + 11 * i) * pos.actZ + (y - 105 - 21);
           x +=  (BigWidth / 2) * pos.actZ;
        }

        if (gfx.size())
        {
            JQuadPtr q = WResourceManager::Instance()->RetrieveTempQuad(gfx);

            if (q.get() && q->mTex)
            {
                float scale = 20.f / q->mHeight;
                if (renderText)
                {
                    float scaleX = (font->GetStringWidth(buf) + 20) / q->mWidth;
                    JRenderer::GetInstance()->RenderQuad(q.get(), x, y, 0, scaleX, scale);
                }
                else
                {
                    for (int j = 0; j < c->nb; ++j)
                    {
                        JRenderer::GetInstance()->RenderQuad(q.get(), x + (scale * q->mWidth * j), y, 0, scale, scale);
                    }
                }
            }
        }

        if (renderText)
        {
            font->SetColor(ARGB(255,0,0,0));
            font->DrawString(buf, x + 5, y + 5);
        }
    }
    
}

MTGCardInstance* CardView::getCard()
{
    return card;
}

TransientCardView::TransientCardView(MTGCardInstance* card, float x, float y)
    : CardGui(card, x, y)
{
}

TransientCardView::TransientCardView(MTGCardInstance* card, const Pos& ref)
    : CardGui(card, ref)
{
}
;

ostream& CardView::toString(ostream& out) const
{
    return (CardGui::toString(out) << " : CardView ::: card : " << card << ";  actX,actY : " << actX << "," << actY << "; t : "
        << t << " ; actT : " << actT);
}
ostream& CardGui::toString(ostream& out) const
{
    return (out << "CardGui ::: x,y " << x << "," << y);
}


SimpleCardEffectRotate::SimpleCardEffectRotate(float rotation): mRotation(rotation)
{
}
    
void SimpleCardEffectRotate::doEffect(Pos * card)
{
    card->t = mRotation;
}

void SimpleCardEffectRotate::undoEffect(Pos * card)
{
    card->t = 0;
}

SimpleCardEffectMask::SimpleCardEffectMask(PIXEL_TYPE mask): mMask(mask)
{
}
    
void SimpleCardEffectMask::doEffect(Pos * card)
{
    card->mask = mMask;
}

void SimpleCardEffectMask::undoEffect(Pos * card)
{
    card->mask = 0;
}

