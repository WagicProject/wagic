#include "PrecompiledHeader.h"
#include "MenuSound.h"

#include "MenuItem.h"
#include "Translate.h"
#include "WResourceManager.h"
#include "ModRules.h"

MenuItem::MenuItem(int id, WFont *font, string text, float x, float y, JQuad * _off, JQuad * _on, const char * particle,
                JQuad * particleTex, bool hasFocus) :
    JGuiObject(id), mFont(font), mX(x), mY(y)
{
    mText = _(text);
    updatedSinceLastRender = 1;
    mParticleSys = NULL;
    hgeParticleSystemInfo * psi = WResourceManager::Instance()->RetrievePSI(particle, particleTex, RETRIEVE_MANAGE); //a few numbers each: they stay
    if (psi)
    {
        mParticleSys = NEW hgeParticleSystem(psi);
        mParticleSys->MoveTo(mX, mY);
    }

    mHasFocus = hasFocus;
    lastDt = 0.001f;
    mScale = 1.0f;
    mTargetScale = 1.0f;

    onQuad = _on;
    offQuad = _off;

    if (hasFocus)
        Entering();
}

void MenuItem::Render()
{
    JRenderer * renderer = JRenderer::GetInstance();

    if (mHasFocus)
    {
        PIXEL_TYPE start = ARGB(46,255,255,200);
        if (mParticleSys)
        {
            //GetHWColor() has red and blue the other way round on a PSP: water got a red glow, fire a blue one
            const hgeColor& c = mParticleSys->info.colColorStart;
            start = SCREEN_COLOR((int) (c.a * 255), (int) (c.r * 255), (int) (c.g * 255), (int) (c.b * 255));
        }
        PIXEL_TYPE colors[] = { ARGB(0,0,0,0), start, ARGB(0,0,0,0), start, };
        renderer->FillRect(255, 0, SCREEN_WIDTH - 165, SCREEN_HEIGHT, colors);//color on main menu right side
        // set additive blending
        renderer->SetTexBlend(BLEND_SRC_ALPHA, BLEND_ONE);
        mParticleSys->Render();
        // set normal blending
        renderer->SetTexBlend(BLEND_SRC_ALPHA, BLEND_ONE_MINUS_SRC_ALPHA);
        mFont->SetColor(ARGB(255,255,255,255));
        offQuad->SetColor(ARGB(60,255,255,255));
        renderer->RenderQuad(offQuad, SCREEN_WIDTH, SCREEN_HEIGHT / 2, 0, 8, 8);//big icon main menu right side
        offQuad->SetColor(ARGB(255,255,255,255));
        onQuad->SetColor(ARGB(255,255,255,255));
        mFont->DrawString(mText.c_str(), SCREEN_WIDTH / 2, 3 * SCREEN_HEIGHT / 4, JGETEXT_CENTER);
        renderer->RenderQuad(onQuad, mX, mY, 0, mScale, mScale);

    }
    else
    {
        renderer->RenderQuad(offQuad, mX, mY, 0, mScale, mScale);
    }
    updatedSinceLastRender = 0;
}

void MenuItem::Update(float dt)
{
    updatedSinceLastRender = 1;
    lastDt = dt;
    if (mScale < mTargetScale)
    {
        mScale += 8.0f * dt;
        if (mScale > mTargetScale)
            mScale = mTargetScale;
    }
    else if (mScale > mTargetScale)
    {
        mScale -= 8.0f * dt;
        if (mScale < mTargetScale)
            mScale = mTargetScale;
    }

    if (mParticleSys)
        mParticleSys->Update(dt);
}

void MenuItem::Entering()
{
    if (mParticleSys)
        mParticleSys->Fire();
    mHasFocus = true;
    mTargetScale = 1.2f;
}

bool MenuItem::Leaving(JButton key)
{
    //a click when the cursor goes to another icon of the main menu (not when the icon itself is chosen)
    if (key != JGE_BTN_OK)
        MenuSound::play(MenuSound::ICON);
    if (mParticleSys)
        mParticleSys->Stop(true);
    mHasFocus = false;
    mTargetScale = 1.0f;
    return true;
}

bool MenuItem::ButtonPressed()
{
    return true;
}

MenuItem::~MenuItem()
{
    SAFE_DELETE(mParticleSys);
}

ostream& MenuItem::toString(ostream& out) const
{
    return out << "MenuItem ::: mHasFocus : " << mHasFocus << " ; mFont : " << mFont << " ; mText : " << mText << " ; mX,mY : "
                    << mX << "," << mY << " ; updatedSinceLastRender : " << updatedSinceLastRender << " ; lastDt : " << lastDt
                    << " ; mScale : " << mScale << " ; mTargetScale : " << mTargetScale << " ; onQuad : " << onQuad
                    << " ; offQuad : " << offQuad << " ; mParticleSys : " << mParticleSys;
}

OtherMenuItem::OtherMenuItem(int id, WFont *font, string text, float x, float y, JQuad * _off, JQuad * _on, JButton _key, bool hasFocus) :
  MenuItem(id, font, text, x, y, _off, _on, "", WResourceManager::Instance()->GetQuad("particles").get(), hasFocus), mKey(_key), mTimeIndex(0)
{

}

OtherMenuItem::~OtherMenuItem()
{

}

void OtherMenuItem::Render()
{
  const int alpha = 255; //(the Trophy Room used to fade in and out while a trophy had not been looked at yet)

  float olds = mFont->GetScale();
  float xPos = SCREEN_WIDTH - 64;
  float yPos = SCREEN_HEIGHT_F-26.f;
  //onQuad->SetHFlip(false);

  switch(mKey)
  {
  case JGE_BTN_PREV:
      xPos = 5;
      //onQuad->SetHFlip(true);
      break;
  default:
      break;
  }

  //onQuad->SetColor(ARGB(abs(alpha),255,255,255));
  mFont->SetScale(1.0f);
  //as wide as the button for a long label; a short one is not blown up to fill it
  mFont->SetScale(std::min(50.0f / mFont->GetStringWidth(mText.c_str()), 50.0f / mFont->GetStringWidth("Trophy Room")));
  //JRenderer::GetInstance()->RenderQuad(onQuad, xPos, yPos+2, 0, mScale, mScale);
  //JRenderer::GetInstance()->FillRoundRect(xPos,yPos+2,mFont->GetStringWidth(mText.c_str()),mFont->GetHeight(),2,ARGB(abs(alpha),255,255,255));
  //the button is as wide as for a long label, whatever the label, which is written in its middle
  const float boxWidth = 50.0f - 3;
  //a plate in the gold and red of the title; without its picture, the plain box of before
  JQuadPtr plate = WResourceManager::Instance()->RetrieveTempQuad("menubutton.png");
  if (plate.get())
  {
    JRenderer * renderer = JRenderer::GetInstance();
    const float centerX = xPos - 2 + plate->mWidth / 2, centerY = yPos + 3 + plate->mHeight / 2;
    plate->SetHotSpot(plate->mWidth / 2, plate->mHeight / 2);
    if (mHasFocus)
    {
      //chosen: lit from behind, larger, and its name in the middle of the screen like the other items of the menu
      renderer->SetTexBlend(BLEND_SRC_ALPHA, BLEND_ONE);
      plate->SetColor(SCREEN_COLOR(110, 255, 214, 130));
      renderer->RenderQuad(plate.get(), centerX, centerY, 0, 1.36f, 2.0f);
      renderer->SetTexBlend(BLEND_SRC_ALPHA, BLEND_ONE_MINUS_SRC_ALPHA);
      plate->SetColor(SCREEN_COLOR(255, 255, 255, 255));
      renderer->RenderQuad(plate.get(), centerX, centerY, 0, 1.12f, 1.12f);
      mFont->SetScale(mFont->GetScale() * 1.12f);
      WFont * big = WResourceManager::Instance()->GetWFont(Fonts::MENU_FONT);
      const float scale = big->GetScale(); //it can be the font of the button itself
      big->SetScale(DEFAULT_MENU_FONT_SCALE);
      big->SetColor(SCREEN_COLOR(255, 255, 255, 255));
      big->DrawString(mText.c_str(), SCREEN_WIDTH / 2, 3 * SCREEN_HEIGHT / 4, JGETEXT_CENTER);
      big->SetScale(scale);
    }
    else
    {
      plate->SetColor(SCREEN_COLOR(255, 205, 205, 205));
      renderer->RenderQuad(plate.get(), centerX, centerY);
    }
    plate->SetHotSpot(0, 0);
    plate->SetColor(SCREEN_COLOR(255, 255, 255, 255));
    mFont->SetColor(SCREEN_COLOR(255, 86, 14, 6));
    //the letters sit in the upper part of the line the font gives them: lowered to the middle of the plate
    mFont->DrawString(mText, xPos + 29, centerY - mFont->GetHeight() / 2 + (mHasFocus ? 5.5f : 5.0f), JGETEXT_CENTER);
    mFont->SetScale(olds);
    return;
  }
  JRenderer::GetInstance()->FillRoundRect(xPos+1, yPos+6, boxWidth, mFont->GetHeight() - 10, 5, ARGB(abs(alpha), 5, 5, 5));
  if(!mHasFocus)
  {
    mFont->SetColor(ARGB(abs(alpha),255,255,255));
    JRenderer::GetInstance()->FillRoundRect(xPos, yPos+5, boxWidth, mFont->GetHeight() - 10, 5, ARGB(abs(alpha), 140, 23, 23));
  }
  else
  {
    mFont->SetColor(ARGB(abs(alpha),5,5,5));
    JRenderer::GetInstance()->FillRoundRect(xPos, yPos+5, boxWidth, mFont->GetHeight() - 10, 5, ARGB(abs(alpha), 140, 140, 140));
  }
  JRenderer::GetInstance()->DrawRoundRect(xPos, yPos+5, boxWidth, mFont->GetHeight() - 10, 5, ARGB(abs(alpha-20), 5, 5, 5));
  mFont->DrawString(mText, xPos + 29, yPos+9, JGETEXT_CENTER);
  mFont->SetScale(olds);
}

void OtherMenuItem::Update(float dt)
{
  MenuItem::Update(dt);
  mTimeIndex += 2*dt;
}
