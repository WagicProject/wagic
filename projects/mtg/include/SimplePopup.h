/*
 * SimplePopup.h
 * Created on: Nov 18, 2010
 *
 *      Simple popup dialog box for displaying information only.
 */

#ifndef SIMPLEPOPUP_H_
#define SIMPLEPOPUP_H_

#pragma once
#include <JGui.h>
#include <JTypes.h>
#include <WFont.h>
#include <DeckMetaData.h>

class SimplePopup: public JGuiController
{

private:
    DeckMetaData * mDeckInformation;
    StatsWrapper *mStatsWrapper;
    bool mClosed;
    MTGAllCards * mCollection;

public:
    SimplePopup(int id, JGuiListener* listener, const int fontId, const char * _title = "", DeckMetaData* deckInfo = NULL, MTGAllCards * collection = NULL, float x = 364, float y = 235);
    ~SimplePopup(void);
    bool isClosed()
    {
        return mClosed;
    }
    MTGAllCards* getCollection()
    {
        return mCollection;
    }
    void Render();
    void Update(DeckMetaData* deckMetaData);

    void Update(float dt);
    void Close();
};

#endif /* SIMPLEPOPUP_H_ */
