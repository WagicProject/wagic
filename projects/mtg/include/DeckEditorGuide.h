#ifndef WAGIC_DECK_EDITOR_GUIDE_H
#define WAGIC_DECK_EDITOR_GUIDE_H

#include "PanelLook.h"
#include "DeckView.h"
#include "DeckStats.h"

// PSP has a 480 x 272 screen. Keep each control in a single bounded slot.
namespace DeckEditorGuide
{
using namespace PanelLook;

inline void action(JButton button, const string& label, float x, float y, float width)
{
    SimpleMenu::RenderButtonHint(button, "", x, y);
    write(label,x+19,y,.95f,white(),JGETEXT_LEFT,width-21);
}

// Which cards the player is looking at: the colour, and what was chosen in "Filter by..."
struct Place
{
    string zone, color, filters;
    JQuad * icon; // of the colour; NULL: all of them
};

inline Place placeOf(const char * zone, int filter, const string& filters, const vector<JQuadPtr>& icons)
{
    static const char * const colors[]={"All colours","Artifacts","Green","Blue","Red","Black","White","Lands"};
    Place place;
    place.zone=_(zone);
    place.color=filter>=0 && filter<8 ? _(colors[filter]) : "";
    place.filters=filters;
    place.icon=filter>0 && filter<=(int)icons.size() ? icons[filter-1].get() : NULL;
    return place;
}

inline string cut(string text, float scale, float width)
{
    WFont * font=WResourceManager::Instance()->GetWFont(Fonts::MAIN_FONT);
    font->SetScale(scale);
    if (font->GetStringWidth(text.c_str())>width)
    {
        while (text.size() && font->GetStringWidth((text+"...").c_str())>width) dropLastLetter(text);
        text+="...";
    }
    font->SetScale(DEFAULT_MAIN_FONT_SCALE);
    return text;
}

inline float widthOf(const string& text, float scale)
{
    WFont * font=WResourceManager::Instance()->GetWFont(Fonts::MAIN_FONT);
    font->SetScale(scale);
    const float width=font->GetStringWidth(text.c_str());
    font->SetScale(DEFAULT_MAIN_FONT_SCALE);
    return width;
}

// One line in the upper right corner, over a width of at most "width". It is always there.
// Returns where it begins
inline float where(const Place& place, float width, PIXEL_TYPE panel)
{
    const float scale=.92f, gap=10, icon=place.icon ? 17 : 0, right=473;
    string shown=place.color;
    if (place.filters.size()) shown=place.icon ? shown+", "+place.filters : place.filters;
    const float zone=widthOf(place.zone,scale);
    shown=cut(shown,scale,width-zone-gap-icon);
    const float text=shown.size() ? widthOf(shown,scale) : 0, all=zone+(shown.size() ? gap+icon+text : 0), left=floorf(right-all);
    JRenderer * r=JRenderer::GetInstance();
    r->FillRect(left-9,0,480-left+9,18,panel);
    write(place.zone,left,2,scale,gold());
    if (place.icon && shown.size()) r->RenderQuad(place.icon,left+zone+gap+6,9,0,.42f,.42f);
    if (shown.size()) write(shown,left+zone+gap+icon,2,scale,white());
    return left-9;
}

inline void controls(DeckView& view, DeckDataWrapper& mainDeck, bool grid, const Place& place,
                     const char * nextZone, bool deck, bool collection, float open)
{
    JRenderer * r=JRenderer::GetInstance();
    DeckDataWrapper * active=view.deck();
    const int size=active->Size();
    const bool selected=grid && view.getActiveCard();
    const bool extra=!deck && !collection;
    const string move=selected ? _("D-pad   Choose card") : extra ? ButtonHints::text("{left} / {right}   Cards") : ButtonHints::text("{up} / {down}   Colour");
    const string start=extra ? ButtonHints::text("{menu}   Collection") : ButtonHints::text("{menu}   Menu");
    const string select=ButtonHints::text("{ctrl}") + string("   ") + _(nextZone);
    const string add=grid && !selected ? _("Pick card") : grid ? _("Actions") : _("Card actions");
    const string swap=deck ? _("Collection") : _("View deck");
    const string face=options[Options::DISABLECARDS].number ? _("Show art") : _("Show text");
    const PIXEL_TYPE panel=SCREEN_COLOR(241,13,12,16);
    char count[80];
    const int total=active->getCount(WSrcDeck::UNFILTERED_COPIES);
    snprintf(count,sizeof(count),"%i",total);
    const string title=deck && !grid ? _("Deck") : place.zone+"   "+count;
    if (!size) write(_("No cards here"),grid ? 240 : 180,124,1,gold(),JGETEXT_CENTER,164);
    if (grid)
    {
        r->FillRect(0,0,480,18,panel);
        write(move,7,2,.9f,white(),JGETEXT_LEFT,110);
        if (!deck && !selected) write(select,128,2,.85f,gold(),JGETEXT_LEFT,100);
        Place all=place;
        all.zone=title;
        where(all,deck || selected ? 340 : 236,0);
        r->FillRect(0,250,480,22,panel);
        if (size) action(JGE_BTN_OK,add,5,254,90);
        if (!extra) action(JGE_BTN_PRI,swap,97,254,92);
        action(JGE_BTN_SEC,_("Back"),191,254,54);
        action(JGE_BTN_CANCEL,face,246,254,89);
        write(ButtonHints::text("{next}   Stats"),339,255,.9f,gold(),JGETEXT_LEFT,59);
        write(start,475,255,.9f,gold(),JGETEXT_RIGHT,75);
        return;
    }

    if (open<=0)
    {
        // The player looks through the cards: only a thin line stays, under them
        where(place,466,panel);
        r->FillRect(0,250,480,22,panel);
        if (size)
        {
            snprintf(count,sizeof(count),"%i / %i",view.getPosition(),size);
            write(count,7,255,.9f,gold(),JGETEXT_LEFT,58);
            action(JGE_BTN_OK,_("Actions"),68,254,72);
        }
        if (!extra) action(JGE_BTN_PRI,swap,140,254,88);
        action(JGE_BTN_CANCEL,face,228,254,84);
        action(JGE_BTN_SEC,_("Back"),312,254,52);
        write(ButtonHints::text("{next}   Stats"),366,255,.9f,gold(),JGETEXT_LEFT,54);
        write(start,475,255,.9f,gold(),JGETEXT_RIGHT,52);
        return;
    }

    const float away=1-open, ri=floorf(213*away), le=-floorf(92*away);
    r->FillRect(le,0,92,272,SCREEN_COLOR(184,8,7,10));
    r->FillRect(267+ri,0,213-ri,272,SCREEN_COLOR(195,8,7,10));
    r->FillRect(276+ri,15,194,221,panel);
    r->DrawRect(276+ri,15,194,221,gold(105));
    write(title,289+ri,25,1.17f,gold(),JGETEXT_LEFT,167);
    if (!extra)
    {
        const float icon=place.icon ? 17 : 0;
        if (place.icon) r->RenderQuad(place.icon,295+ri,52,0,.42f,.42f);
        const string shown=place.filters.empty() ? place.color : place.icon ? place.color+", "+place.filters : place.filters;
        write(cut(shown,.95f,167-icon),289+ri+icon,45,.95f,white(225));
    }
    r->FillRect(289+ri,65,167,1,gold(85));
    if (size) action(JGE_BTN_OK,add,289+ri,74,165);
    if (!extra) action(JGE_BTN_PRI,swap,289+ri,95,165);
    action(JGE_BTN_CANCEL,face,289+ri,116,165);
    action(JGE_BTN_SEC,_("Back"),289+ri,137,165);
    if (!deck) write(select,289+ri,157,.95f,white(),JGETEXT_LEFT,166);
    r->FillRect(289+ri,178,167,1,gold(85));
    snprintf(count,sizeof(count),_("%i cards in deck").c_str(),mainDeck.getCount(WSrcDeck::UNFILTERED_COPIES));
    write(count,289+ri,187,1,gold(),JGETEXT_LEFT,164);
    snprintf(count,sizeof(count),_("%i lands").c_str(),mainDeck.getCount(Constants::MTG_COLOR_LAND));
    write(count,289+ri,206,.93f,white(220),JGETEXT_LEFT,164);

    SimpleMenu::RenderButtonHint(JGE_BTN_LEFT,"",25+le,86);
    SimpleMenu::RenderButtonHint(JGE_BTN_RIGHT,"",49+le,86);
    write(_("Cards"),46+le,105,.95f,white(),JGETEXT_CENTER,80);
    if (!extra)
    {
        SimpleMenu::RenderButtonHint(JGE_BTN_UP,"",25+le,138);
        SimpleMenu::RenderButtonHint(JGE_BTN_DOWN,"",49+le,138);
        write(_("Colour"),46+le,157,.95f,white(),JGETEXT_CENTER,80);
    }
    r->FillRect(0,244,480,28,panel);
    if (size)
    {
        snprintf(count,sizeof(count),"%i / %i",view.getPosition(),size);
        write(count,12,251,.94f,white());
    }
    write(ButtonHints::text("{prev} / {next}   Deck stats"),172,251,.95f,gold(),JGETEXT_CENTER,145);
    write(extra ? start : ButtonHints::text("{menu}   Save, filter, view"),468,251,.95f,gold(),JGETEXT_RIGHT,204);
}

inline int pageCount(const StatsWrapper& s)
{
    return 8+std::max(0,((int)s.aiDeckStats.size()-1)/10);
}

inline void number(int n, float x, float y, float width=28)
{
    char text[24];
    sprintf(text,"%i",n);
    write(text,x,y,.93f,n ? white() : grey(140),JGETEXT_RIGHT,width);
}

// Under a symbol or on a bar: x is the middle, however many digits there are
inline void centred(int n, float x, float y, float width)
{
    char text[24];
    sprintf(text,"%i",n);
    write(text,x,y,.93f,n ? white() : grey(140),JGETEXT_CENTER,width);
}

// The same in the tables of the other versions, whose columns are narrow: a long number gets smaller
inline void centred(const char * text, float x, float y, float width)
{
    WFont * font=WResourceManager::Instance()->GetWFont(Fonts::MAIN_FONT);
    const float full=font->GetStringWidth(text);
    if (full>width) y+=font->GetHeight()*(1-width/full)/2;
    write(text,x,y,DEFAULT_MAIN_FONT_SCALE,white(),JGETEXT_CENTER,width);
}

inline void row(const string& name, int n, int y)
{
    write(name,22,y,.95f,white(230),JGETEXT_LEFT,174);
    number(n,246,y,48);
}

inline void note(const char * title, const char * const * lines, int n)
{
    write(_(title),278,51,1.07f,gold(),JGETEXT_LEFT,180);
    for (int i=0;i<n;++i)
        write(ButtonHints::text(lines[i]),278,80+i*17,.96f,white(238),JGETEXT_LEFT,180);
}

// Keep the explanation beside the numbers, including examples that can
// be tested in the next duel. The suggested mix is for Classic.
inline void stats(StatsWrapper& s, const vector<JQuadPtr>& icons)
{
    static const char * titles[]={"","Deck overview","Mana curve","Creature costs","Noncreature spells",
                                "Mana production","Mana balance","Draw odds","Match record"};
    const int page=std::min(8,s.currentPage);
    char buf[96];
    JRenderer * r=JRenderer::GetInstance();
    r->FillRect(0,0,480,272,SCREEN_COLOR(212,7,6,10));
    write(_(titles[page]),14,9,1.28f,gold(),JGETEXT_LEFT,360);
    snprintf(buf,sizeof(buf),"%i / %i",s.currentPage,pageCount(s));
    write(buf,464,12,1,grey(),JGETEXT_RIGHT);
    SimpleMenu::RenderPanel(12,36,246,206);
    SimpleMenu::RenderPanel(266,36,202,206);
    write(ButtonHints::text("{prev}   Previous"),16,252,.95f,gold());
    action(JGE_BTN_SEC,_("Back to cards"),182,252,137);
    write(ButtonHints::text("{next}   Next"),462,252,.95f,gold(),JGETEXT_RIGHT);
    if (page==1)
    {
        row(_("Cards"),s.cardCount,44);
        row(_("Lands"),s.countLands,60);
        row(_("Creatures"),s.countCreatures,76);
        row(_("Instants"),s.countInstants,92);
        row(_("Enchantments"),s.countEnchantments,108);
        row(_("Sorceries"),s.countSorceries,124);
        snprintf(buf,sizeof(buf),_("Average cost    %.2f").c_str(),s.avgManaCost);
        write(buf,22,145,.98f,gold(),JGETEXT_LEFT,218);
        if (s.cardCount>=7)
        {
            snprintf(buf,sizeof(buf),_("No land in first 7     %.1f%%").c_str(),s.noLandsProbInTurn[0]);
            write(buf,22,163,.94f,white(),JGETEXT_LEFT,218);
        }
        row(_("Total price (credits)"),s.totalPrice,181);
        row(_("Games played"),s.gamesPlayed,199);
        snprintf(buf,sizeof(buf),_("Win rate    %i%%").c_str(),s.percentVictories);
        write(buf,22,217,.94f,white());
        const char * tips[]={"For a 60-card Classic deck,","try 24 lands to start.","","Cheap decks can use fewer.",
                            "Expensive cards may need","more lands or extra mana.","","Press {next} to see when you","can play your cards."};
        note("Where to start",tips,9);
    }
    else if (page<=4)
    {
        const int * costs=page==2 ? s.countCardsPerCost : page==3 ? s.countCreaturesPerCost : s.countSpellsPerCost;
        const int (*colors)[Constants::MTG_NB_COLORS+1]=page==2 ? s.countCardsPerCostAndColor :
            page==3 ? s.countCreaturesPerCostAndColor : s.countSpellsPerCostAndColor;
        const float avg=page==2 ? s.avgManaCost : page==3 ? s.avgCreatureCost : s.avgSpellCost;
        write(_("Cost"),20,45,.9f,gold());
        write(_("Cards"),78,45,.9f,gold(),JGETEXT_CENTER,52);
        for (int j=0;j<6;++j) r->RenderQuad(icons[j].get(),124+j*23,51,0,.45f,.45f);
        int peak=1;
        for (int i=0;i<=Constants::STATS_MAX_MANA_COST;++i) peak=std::max(peak,costs[i]);
        for (int i=0;i<=Constants::STATS_MAX_MANA_COST;++i)
        {
            const int y=64+15*i;
            snprintf(buf,sizeof(buf),i==Constants::STATS_MAX_MANA_COST ? "%i+" : "%i",i);
            write(buf,22,y,.93f,gold());
            // The bar grows to both sides of its number, and is never narrower than that
            const float bar=costs[i] ? 24+28.f*costs[i]/peak : 0;
            r->FillRect(78-bar/2,y,bar,11,SCREEN_COLOR(158,151,105,42));
            centred(costs[i],78,y,24);
            for (int j=0;j<6;++j) if (colors[i][j]) centred(colors[i][j],124+j*23,y,20);
        }
        snprintf(buf,sizeof(buf),_("Average cost    %.2f").c_str(),avg);
        write(buf,22,218,.96f,gold());
        const char * all[]={"Read each row as a cost.","The bar counts nonlands.","","Try a peak at 2 or 3 mana","and fewer cards at 5+.","","If you often pass early","turns, swap a costly card","for a cheaper play."};
        const char * creatures[]={"Can you play a creature","by turn two?","","Fast decks want several","one- and two-mana threats.","","A slower deck can use","cheap blockers to survive","until bigger creatures arrive."};
        const char * spells[]={"Leave mana for a reply.","","A two-mana creature and","a one-mana trick fit into","a three-mana turn.","","If removal is too expensive,","try cheaper answers to","early threats."};
        note(page==2 ? "Shape your curve" : page==3 ? "Early creatures" : "Room to respond",
             page==2 ? all : page==3 ? creatures : spells,9);
    }
    else if (page==5)
    {
        const char * heads[]={"Basic","Other land","Nonland","Total"};
        for (int j=0;j<4;++j) write(_(heads[j]),68+j*51,52,.82f,gold(),JGETEXT_CENTER,49);
        for (int j=0;j<6;++j)
        {
            const int y=79+25*j;
            r->RenderQuad(icons[j].get(),31,y+5,0,.54f,.54f);
            const int a=s.countBasicLandsPerColor[j],b=s.countLandsPerColor[j],c=s.countNonLandProducersPerColor[j];
            centred(a,68,y,48); centred(b,119,y,48); centred(c,170,y,48); centred(a+b+c,221,y,48);
        }
        const char * tips[]={"A source makes mana.","A Forest makes green.","","Count lands first. You may","need mana to cast a card","that makes more mana.","","A land that makes two","colours can count in both."};
        note("Can you cast it?",tips,9);
    }
    else if (page==6)
    {
        int landSum=0, costSum=0;
        for (int j=1;j<=5;++j)
        {
            landSum+=s.countBasicLandsPerColor[j]+s.countLandsPerColor[j];
            costSum+=s.totalCostPerColor[j];
        }
        write(_("Land sources"),87,51,.91f,gold(),JGETEXT_CENTER,90);
        write(_("Mana symbols"),194,51,.91f,white(),JGETEXT_CENTER,100);
        for (int j=1;j<=5;++j)
        {
            const int y=75+30*(j-1);
            r->RenderQuad(icons[j].get(),29,y+8,0,.51f,.51f);
            for (int col=0;col<2;++col)
            {
                const int n=col ? s.totalCostPerColor[j] : s.countBasicLandsPerColor[j]+s.countLandsPerColor[j];
                const int sum=col ? costSum : landSum;
                const int x=47+col*106;
                if (sum) snprintf(buf,sizeof(buf),"%i   %.0f%%",n,100.f*n/sum);
                else snprintf(buf,sizeof(buf),"-");
                write(buf,x,y,.9f,white(),JGETEXT_LEFT,87);
                r->FillRect(x,y+16,86,3,grey(70));
                if (sum) r->FillRect(x,y+16,86.f*n/sum,3,col ? grey() : gold());
            }
        }
        const char * sources[]={"Left shows the colours","your lands can make.","Right shows the coloured","symbols your cards cost.","","If most costs are green","but few lands make green,","try replacing a land with","a Forest."};
        note("Compare the bars",sources,9);
    }
    else if (page==7)
    {
        write(_("Drawn"),22,50,.9f,gold());
        write(_("No lands"),136,50,.9f,gold(),JGETEXT_RIGHT);
        write(_("No creatures"),246,50,.9f,gold(),JGETEXT_RIGHT);
        for (int i=0;i<Constants::STATS_FOR_TURNS;++i)
        {
            const int y=74+i*20;
            number(i+7,52,y);
            for (int j=0;j<2;++j)
            {
                if (s.cardCount>=7+i) snprintf(buf,sizeof(buf),"%.2f%%",j ? s.noCreaturesProbInTurn[i] : s.noLandsProbInTurn[i]);
                else snprintf(buf,sizeof(buf),"-");
                write(buf,j ? 246 : 136,y,.94f,white(),JGETEXT_RIGHT);
            }
        }
        const char * tips[]={"Row 7 is your opening","hand before mulligans.","","A 5% chance means about","one hand in twenty.","","Too many landless starts?","Try one more land and","check the odds again."};
        note("Opening hands",tips,9);
    }
    else
    {
        const int first=(s.currentPage-8)*10;
        if (!s.gamesPlayed) write(_("No games yet"),135,117,1,gold(),JGETEXT_CENTER);
        for (int i=first;i<std::min(first+10,(int)s.aiDeckStats.size());++i)
        {
            DeckStat * d=&s.aiDeckStats[i];
            const int y=51+18*(i-first);
            write(s.aiDeckNames[i],22,y,.92f,white(),JGETEXT_LEFT,125);
            snprintf(buf,sizeof(buf),"%i/%i   %i%%",d->victories,d->nbgames,d->percentVictories());
            write(buf,247,y,.9f,gold(),JGETEXT_RIGHT,92);
        }
        const char * tips[]={"Each row shows wins","over games played against","one AI deck.","","Look for repeated losses.","Try changing one card,","then play that deck again.","","One game tells you little."};
        note("Test a change",tips,9);
    }
}
}
#endif
