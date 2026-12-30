#ifndef _GUIAVATARS_H_
#define _GUIAVATARS_H_

#include "GuiLayers.h"

struct GuiAvatar;
struct GuiGameZone;
class GuiGraveyard;
class GuiLibrary;
class GuiOpponentHand;
class GuiExile;
class GuiCommandZone;
class GuiSideboard;
class GuiAvatars: public GuiLayer
{
protected:
    GuiAvatar* self, *opponent;
    GuiGraveyard* selfGraveyard, *opponentGraveyard;
    GuiLibrary* selfLibrary, *opponentLibrary;
    GuiOpponentHand *opponentHand;
    GuiExile* selfExile, *opponentExile;
    GuiCommandZone* selfCommandZone, *opponentCommandZone;
    GuiSideboard* selfSideboard;
    GuiAvatar* active;

public:
    GuiAvatars(DuelLayers* duelLayers);
    ~GuiAvatars();

    GuiAvatar* GetSelf();
    GuiAvatar* GetOpponent();
    GuiGameZone* openPile(); //the pile whose cards are shown, or NULL
    void Update(float dt);
    void Render();
    void Activate(PlayGuiObject* c);
    void Deactivate(PlayGuiObject* c);
    int receiveEventPlus(WEvent*);
    int receiveEventMinus(WEvent*);
    bool CheckUserInput(JButton key);
    float LeftBoundarySelf();
};

#endif // _GUIAVATARS_H_
