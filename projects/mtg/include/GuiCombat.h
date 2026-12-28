#ifndef _GUICOMBAT_H_
#define _GUICOMBAT_H_

#include <vector>
#include "WEvent.h"
#include "CardGui.h"
#include "MTGCardInstance.h"
#include "DamagerDamaged.h"

/*
** Keeps track of the combat damage, and asks the player how to divide it among several blockers.
** The damage can be divided in any way: since 2024 the rules don't have an order of blockers anymore.
*/
class GuiCombat: public GuiLayer
{
protected:
    AttackerDamaged* activeAtk; //the one whose damage is being divided
    size_t mSelected; //index of one of its blockers
    bool mIsOpen;
    float mOpenTime;
    CombatStep step;

    void validateDamage();
    int resolve();

    static bool isDeathtouch(AttackerDamaged* attacker);
    static int getLethalDamage(AttackerDamaged* attacker, DefenserDamaged* blocker);
    int getDamageLeft(AttackerDamaged* attacker);
    bool isEverybodyDead(AttackerDamaged* attacker);
    void suggestDamage(AttackerDamaged* attacker);
    bool takeOne(DefenserDamaged* receiver);
    void toggleKill(DefenserDamaged* blocker);
    void finishDamage(AttackerDamaged* attacker);
    void giveUpToLethal(AttackerDamaged* attacker, DefenserDamaged* blocker);

    void open(AttackerDamaged* attacker);
    void close();
    void confirm();
    string getDivision();
    AttackerDamaged* getShown(AttackerDamaged* from, int direction);
    bool clickOn(int x, int y);

    void renderBlocker(DefenserDamaged* blocker, bool isSelected);
    void renderOpponent(float x);
    void renderAttacker();

public:

    vector<AttackerDamaged*> attackers;
    void autoaffectDamage(AttackerDamaged* attacker, CombatStep);

    GuiCombat(GameObserver* go);
    ~GuiCombat();
    virtual void Update(float dt);
    virtual void Render();
    bool isOpen() const { return mIsOpen; }
    bool clickOK();
    void replay(const string& division);
    virtual bool CheckUserInput(JButton key);
    virtual int receiveEventPlus(WEvent* e);
    virtual int receiveEventMinus(WEvent* e);
    typedef vector<AttackerDamaged*>::iterator inner_iterator;
};

#endif // _GUICOMBAT_H_
