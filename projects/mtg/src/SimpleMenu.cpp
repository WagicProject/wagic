#include "PrecompiledHeader.h"
#include "TranslateKeys.h"

#include "SimpleMenu.h"
#include "SimpleMenuItem.h"
#include "JTypes.h"
#include "GameApp.h"
#include "Translate.h"
#include "PanelLook.h"

namespace
{
#ifdef TOUCH_ENABLED
    const float kLine = 30;
#else
    const float kLine = 21;
#endif
    const float kTitle = 25, kFooter = 21, kEdge = 6;
    const float kTextScale = 1.2f;
}

SimpleMenu::SimpleMenu(JGE* jge, WResourceManager*, int id, JGuiListener* listener, int, float x, float y, const char * _title, int _maxItems, bool centerHorizontal, bool centerVertical)
    : JGuiController(jge, id, listener), mCenterHorizontal(centerHorizontal), mCenterVertical(centerVertical)
{
    autoTranslate = true;
    isMultipleChoice = false;
    mHeight = mWidth = 0;
    mX = x;
    mY = y;
    title = _(_title);
    startId = 0;
    maxItems = _maxItems;
    timeOpen = 0;
    mClosed = false;
    mBackItem = NULL;
    mLaidOut = -1;
    selectionTargetY = selectionY = 0;
}

SimpleMenu::~SimpleMenu()
{
    SAFE_DELETE(mBackItem); //the other entries are deleted with the controller
}

void SimpleMenu::RenderStar(float x, float y, float width, float height, float waist, PIXEL_TYPE color)
{
    // A closed triangle fan around the centre of the four-pointed star.
    float xs[] = { x, x, x+waist, x+width, x+waist, x, x-waist, x-width, x-waist, x };
    float ys[] = { y, y-height, y-waist, y, y+waist, y+height, y+waist, y, y-waist, y-height };
    JRenderer::GetInstance()->FillPolygon(xs, ys, 10, color);
}

void SimpleMenu::RenderPanel(float x, float y, float width, float height)
{
    JRenderer* renderer = JRenderer::GetInstance();
    const PIXEL_TYPE border = SCREEN_COLOR(255, 138, 122, 88);
    renderer->FillRect(x - 2, y - 2, width + 4, height + 4, SCREEN_COLOR(90, 0, 0, 0)); //soft edge
    renderer->FillRect(x, y, width, height, SCREEN_COLOR(242, 14, 15, 20));
    renderer->FillRect(x, y, width, 1, border);
    renderer->FillRect(x, y + height - 1, width, 1, border);
    renderer->FillRect(x, y, 1, height, border);
    renderer->FillRect(x + width - 1, y, 1, height, border);
}

void SimpleMenu::RenderHighlight(float x, float y, float width, float height)
{
    JRenderer* renderer = JRenderer::GetInstance();
    renderer->FillRect(x, y, width, height, SCREEN_COLOR(105, 196, 142, 48));
    renderer->FillRect(x, y, 2, height, SCREEN_COLOR(255, 255, 205, 96));
}

float SimpleMenu::RenderButtonHint(JButton action, const string& text, float x, float y)
{
    ButtonHints::draw(action,x+7,y+6,.45f);
    if (text.empty())
        return x + 15;
    WFont * font = WResourceManager::Instance()->GetWFont(Fonts::MAIN_FONT);
    font->SetScale(SCALE_NORMAL);
    font->SetColor(SCREEN_COLOR(220, 255, 255, 255));
    font->DrawString(text.c_str(), x + 17, y);
    return x + 17 + font->GetStringWidth(text.c_str()) + 14;
}

PIXEL_TYPE SimpleMenu::TextColor(bool selected)
{
    return SCREEN_COLOR(selected ? 255 : 190, 255, 255, 255);
}

float SimpleMenu::firstLine() const
{
    return mY + (title.empty() ? kEdge : kTitle + 4);
}

//Where everything goes, once it is known what is in the menu
void SimpleMenu::layout()
{
    mLaidOut = mCount;
    WResourceManager * resources = WResourceManager::Instance();
    WFont * font = resources->GetWFont(Fonts::MAIN_FONT), * titleFont = resources->GetWFont(Fonts::OPTION_FONT);
    mWidth = 150;
    font->SetScale(kTextScale);
    for (int i = 0; i < mCount; ++i)
        mWidth = MAX(mWidth, font->GetStringWidth(static_cast<SimpleMenuItem*> (mObjects[i])->getText().c_str()) + 32);
    font->SetScale(DEFAULT_MAIN_FONT_SCALE);
    titleFont->SetScale(SCALE_NORMAL);
    mWidth = MIN(440.0f, MAX(mWidth, titleFont->GetStringWidth(title.c_str()) + 28));

    const float top = title.empty() ? kEdge : kTitle + 4;
    mHeight = top + MIN(mCount, maxItems) * kLine + kFooter + 3;
    if (mCenterHorizontal)
        mX = floorf((SCREEN_WIDTH_F - mWidth) / 2);
    if (mCenterVertical)
        mY = floorf((SCREEN_HEIGHT_F - mHeight) / 2);
    for (int i = 0; i < mCount; ++i)
        static_cast<SimpleMenuItem*> (mObjects[i])->Relocate(mX + mWidth / 2, firstLine() + i * kLine);
    if (mCurr < mCount)
        selectionTargetY = selectionY = firstLine() + mCurr * kLine;
}

void SimpleMenu::Render()
{
    if (mLaidOut != mCount)
        layout();
    JRenderer * renderer = JRenderer::GetInstance();
    const float open = timeOpen < 0 ? -timeOpen : MIN(1.0f, timeOpen);
    RenderPanel(mX, mY, mWidth, mHeight * open);
    renderer->SetTexBlend(BLEND_SRC_ALPHA, BLEND_ONE_MINUS_SRC_ALPHA);
    const float bottom = mY + mHeight * open;

    if (!title.empty() && mY + kTitle < bottom)
    {
        WFont * font = WResourceManager::Instance()->GetWFont(Fonts::OPTION_FONT);
        font->SetScale(SCALE_NORMAL);
        const float width = font->GetStringWidth(title.c_str());
        if (width > mWidth - 20)
            font->SetScale((mWidth - 20) / width);
        font->SetColor(PanelLook::gold());
        font->DrawString(title.c_str(), mX + 12, mY + 6);
        font->SetScale(SCALE_NORMAL);
        renderer->FillRect(mX + 8, mY + kTitle, mWidth - 16, 1, SCREEN_COLOR(160, 92, 84, 66));
    }
    if (open >= 1 && mCurr < mCount)
        RenderHighlight(mX + 4, selectionY - kLine * startId, mWidth - 8, kLine - 1);
    for (int i = startId; i < startId + maxItems && i < mCount; ++i)
    {
        SimpleMenuItem * item = static_cast<SimpleMenuItem*>(mObjects[i]);
        const float y = item->getY() - kLine * startId;
        if (y + kLine > bottom)
            break;
        PanelLook::write(item->getText(), mX + 14, y + (kLine - 15) / 2, kTextScale, TextColor(item->hasFocus()), JGETEXT_LEFT, mWidth - 24);
        const string description = item->hasFocus() ? item->getDescription() : "";
        if (description.size())
        {
            WFont * font = WResourceManager::Instance()->GetWFont(Fonts::MAIN_FONT);
            RenderPanel(mX + mWidth + 5, mY + 10, font->GetStringWidth(description.c_str()) + 10, font->GetHeight() + 8);
            PanelLook::write(description, mX + mWidth + 10, mY + 15, 1, TextColor(true));
        }
    }
    if (open < 1)
        return;
    if (mCount > maxItems)
    {
        const float height = maxItems * kLine, part = MAX(8.0f, height * maxItems / mCount);
        renderer->FillRect(mX + mWidth - 4, firstLine(), 2, height, SCREEN_COLOR(255, 70, 64, 50));
        renderer->FillRect(mX + mWidth - 4, firstLine() + (height - part) * startId / (mCount - maxItems), 2, part, SCREEN_COLOR(255, 214, 178, 96));
    }
    //what the buttons do. A choice that must be made has no way back, and says none
    const float x = RenderButtonHint(JGE_BTN_OK, _("Choose"), mX + 10, bottom - kFooter + 4);
    if (canGoBack())
        RenderButtonHint(JGE_BTN_SEC, _("Back"), x, bottom - kFooter + 4);
}

bool SimpleMenu::canGoBack() const
{
    if (mBackItem || !mBackListed)
        return true;
    for (int i = 0; i < mCount; ++i)
        if (mObjects[i]->GetId() == mBackId)
            return true;
    return false;
}

//The button that goes back does what "Cancel" does, which is not in the list
bool SimpleMenu::goBack()
{
    if (!mBackItem)
        return pressBack();
    if (!mListener)
        return false;
    if (mCurr < mCount)
        mObjects[mCurr]->Leaving(JGE_BTN_OK);
    if (sSound) sSound(SOUND_BACK);
    mCurr = mCount; //where it is: some listeners look at the place, and not at the number
    mListener->ButtonPressed(mId, mBackId);
    return true;
}

bool SimpleMenu::CheckUserInput(JButton key)
{
    // a dude may have clicked somewhere, we're gonna select the closest object from where he clicked
    // since we know we are in a menu, we just need to check one cardinality
    int x = -1, y = -1;
    int n = mCurr;
    
    if ((key == JGE_BTN_NONE) && mEngine->GetLeftClickCoordinates(x, y))
    {

        // first scan the buttons on the screen and then process the other gui elements
        for (size_t i = 0; i < mButtons.size(); i++)
        {
            if (mButtons[i]->ButtonPressed())
            {
                mEngine->LeftClickedProcessed();
                return true;
            }
        }
        
        if (mObjects.size())
        {
            float top, left;
            float menuTopEdge =  firstLine();
            float menuBottomEdge = mY + mHeight - (kFooter);
            
            if (y < menuTopEdge)
                n = (mCurr - 1) > 0 ? mCurr -1 : 0;
            else if (y >= menuBottomEdge)
                n = (mCurr + 1) < mCount ? mCurr + 1 : mCurr - 1;
            else
            {
                for (int i = 0; i < mCount; i++)
                {
                    if (mObjects[i]->getTopLeft(top, left))
                    {
                        top -= kLine * startId;
                        if ( (y > top) && (y <= (top + kLine)) )
                            n = i;
                    }   
                }
            }
            
            // check bounds of n. 
            if ( n < 0 ) 
                n = 0;
            if ( n >= mCount ) 
                n = mCount - 1;
            
            // check to see if the user clicked 
            if( n-mCurr > this->maxItems+1 )
                n = mCurr+1;//we don't want to increment pages at a time.
            if (n != mCurr && mObjects[mCurr] != NULL && mObjects[mCurr]->Leaving(JGE_BTN_DOWN))
            {
                mCurr = n;
                mObjects[mCurr]->Entering();
            }
            // if the same object was selected process click
            else if (n == mCurr && mObjects[mCurr] != NULL && mObjects[mCurr]->Leaving(JGE_BTN_OK))
            {
                mObjects[mCurr]->Entering();
            }

            mEngine->LeftClickedProcessed();
            mEngine->ResetInput();
            return true;
        }
        mEngine->LeftClickedProcessed();
    }
    else if (key == JGE_BTN_SEC && (isClosing() || goBack()))
        return true; //the button that goes back, the same in every menu
    else if (key == mCancelButton && mBackItem)
        return isClosing() || goBack();
    else if (key == JGE_BTN_CANCEL)
        return true; //there is nothing more to tell about an entry. (Some screens took this for one of their entries)
    else
        return JGuiController::CheckUserInput(key);
    
    return false;
}


void SimpleMenu::Update(float dt)
{
    const bool wasClosing = isClosing();
    JGuiController::Update(dt);
    if (mCurr >= mCount)
        ; //on its way back
    else if (mCurr > startId + maxItems - 1)
        startId = mCurr - maxItems + 1;
    else if (mCurr < startId) startId = mCurr;
 
    selectionY += (selectionTargetY - selectionY) * MIN(1.0f, 22 * dt);
    if (isClosing() && !wasClosing)
    {
        //It begins to close now, and ends in a later update, when its owner looks for that. (In a slow frame it ended at
        //once, nobody saw it, and the menu stayed on the screen)
    }
    else if (timeOpen < 0)
    {
        timeOpen += dt * 10;
        if (timeOpen >= 0)
        {
            timeOpen = 0;
            mClosed = true;
        }
    }
    else
    {
        mClosed = false;
        timeOpen += dt * 10;
    }
}

void SimpleMenu::Add(int id, const string& text, string desc, bool forceFocus)
{
#ifndef TOUCH_ENABLED
    if (id == mBackId && !mBackItem && (text == "Cancel" || text == ::_("Cancel")))
    {
        //Every menu has a button that goes back, written at the bottom: no line for it. It is still there, after the
        //others and not counted, for who chooses by its place (the computer players do)
        mBackItem = NEW SimpleMenuItem(this, id, Fonts::MAIN_FONT, text, 0, 0, false, autoTranslate);
        mBackItem->setIsSelectionValid(true);
        mObjects.push_back(mBackItem);
        return;
    }
#endif
    SimpleMenuItem * smi = NEW SimpleMenuItem(this, id, Fonts::MAIN_FONT, text, 0, 0, (mCount == 0), autoTranslate);
    smi->setDescription(desc);
    if (mBackItem)
        mObjects.pop_back();
    JGuiController::Add(smi);
    if (mBackItem)
        mObjects.push_back(mBackItem);
    if (forceFocus)
    {
        mObjects[mCurr]->Leaving(JGE_BTN_DOWN);
        mCurr = mCount - 1;
        smi->Entering();
    }
}

void SimpleMenu::Close()
{
    timeOpen = -1.0;
}
