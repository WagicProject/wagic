/*
A class for very simple menus structure
*/
#ifndef _SIMPLEMENU_H_
#define _SIMPLEMENU_H_

#include <string>
#include <JGui.h>
#include "WFont.h"
#include "hge/hgeparticle.h"
#include "WResourceManager.h"
#include "WResource_Fwd.h"

class SimpleMenuItem;

class SimpleMenu: public JGuiController
{
private:
    float mHeight, mWidth, mX, mY;
    std::string title;
    int maxItems, startId;
    float selectionY;
    float timeOpen;
    bool mClosed;

    bool mCenterHorizontal;
    bool mCenterVertical;
    int mLaidOut; //how many entries it was laid out for
    SimpleMenuItem * mBackItem; //"Cancel": not shown, see Add

    void layout();
    float firstLine() const;
    bool canGoBack() const;
    bool goBack();

public:
    bool autoTranslate;
    bool isMultipleChoice;
    SimpleMenu(JGE*, WResourceManager*, int id, JGuiListener* listener, int fontId, float x, float y, const char * _title = "", int _maxItems = 7, bool centerHorizontal = true, bool centerVertical = true);
    virtual ~SimpleMenu();
    virtual void Render();
    virtual bool CheckUserInput(JButton key);
    virtual void Update(float dt);
    using JGuiController::Add;
    virtual void Add(int id, const string &Text, string desc = "", bool forceFocus = false);
    int getmCurr(){return mCurr;}
    int controllerId() const { return mId; }
    float getWidth(){return mWidth; }
    virtual void Close();

    float selectionTargetY;
    bool isClosing() const { return timeOpen < 0; }
    virtual bool isClosed() const
    {
        return mClosed;
    }

    //The look shared by all the menus
    static void RenderStar(float x, float y, float width, float height, float waist, PIXEL_TYPE color);
    static void RenderPanel(float x, float y, float width, float height);
    static void RenderHighlight(float x, float y, float width, float height);
    static PIXEL_TYPE TextColor(bool selected);

    //A button of the gamepad and what it does. Returns the x position after it, so that they can be chained.
    static float RenderButtonHint(JButton action, const string& text, float x, float y);
};

#endif
