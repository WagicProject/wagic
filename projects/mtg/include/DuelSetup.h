#ifndef _DUELSETUP_H_
#define _DUELSETUP_H_

//How long a match is, or which tournament. The order is that of the entries of the list
enum ENUM_CNOGMENU_ITEMS
{
  CNOGMENU_ITEM_SINGLE_GAME,
  CNOGMENU_ITEM_CONTINUE_TOURNAMENT,
  CNOGMENU_ITEM_BESTOF3,
  CNOGMENU_ITEM_BESTOF5,
  CNOGMENU_ITEM_BESTOF7,
  CNOGMENU_ITEM_BESTOF13,
  CNOGMENU_ITEM_DELTA2,
  CNOGMENU_ITEM_DELTA3,
  CNOGMENU_ITEM_CONSECUTIVE2,
  CNOGMENU_ITEM_CONSECUTIVE3,
  CNOGMENU_ITEM_3GAMES,
  CNOGMENU_ITEM_5GAMES,
  CNOGMENU_ITEM_10GAMES,
  CNOGMENU_ITEM_25GAMES,
  CNOGMENU_ITEM_50GAMES,
  CNOGMENU_ITEM_100GAMES,
  CNOGMENU_ITEM_BESTOF7PLAYOFF,
  CNOGMENU_ITEM_KO,
  CNOGMENU_ITEM_DOUBLEKO,
  CNOGMENU_ITEM_ROUNDROBIN,
  CNOGMENU_ITEM_CANCEL
};

/** What was chosen in the Duel screen (PlayScreen), for GameStateDuel to start with. The format is in GameApp::rules */
struct DuelSetup
{
    bool valid; //GameStateDuel takes it once
    int match;  //CNOGMENU_ITEM_...
    int deckId;
    bool premade; //one of the ready-made decks, for a player who has none
    int opponent; //the number of the deck, or GameStateDuel::MENUITEM_EVIL_TWIN
    bool draft; //the next duel of the draft: both decks come from there
    DuelSetup() : valid(false), match(CNOGMENU_ITEM_SINGLE_GAME), deckId(0), premade(false), opponent(0), draft(false) {}
};

#endif
