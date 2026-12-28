#include "PrecompiledHeader.h"

#include "Translate.h"
#include "GameOptions.h"
#include "WResourceManager.h"
#include "TranslateKeys.h"
#include "WFont.h"
#ifdef SDL_CONFIG
#include <SDL.h>
#endif
#ifdef QT_CONFIG
#include <QKeySequence>
#endif
using std::string;
using std::map;

static map<const LocalKeySym, KeyRep> fattable;
static map<const JButton, KeyRep> slimtable;

namespace
{
    struct PadButton
    {
        JButton standard;
        const char * token;
        const char * label;
        int x, y;
        const char * sprite;
        unsigned int key;
    };
#ifdef PSP
#define PAD_KEY(k) PSP_CTRL_##k
#else
#define PAD_KEY(k) 0
#endif
    const PadButton buttons[] = {
        {JGE_BTN_UP,     "{up}",     "Up",       0,0,"iconspsp0",PAD_KEY(UP)},
        {JGE_BTN_DOWN,   "{down}",   "Down",     1,0,"iconspsp1",PAD_KEY(DOWN)},
        {JGE_BTN_LEFT,   "{left}",   "Left",     2,0,"iconspsp2",PAD_KEY(LEFT)},
        {JGE_BTN_RIGHT,  "{right}",  "Right",    3,0,"iconspsp3",PAD_KEY(RIGHT)},
        {JGE_BTN_OK,     "{ok}",     "Cross",    7,0,"iconspsp7",PAD_KEY(CROSS)},
        {JGE_BTN_CANCEL, "{view}",   "Triangle", 5,0,"iconspsp5",PAD_KEY(TRIANGLE)},
        {JGE_BTN_PRI,    "{pri}",    "Square",   6,0,"iconspsp6",PAD_KEY(SQUARE)},
        {JGE_BTN_SEC,    "{back}",   "Circle",   4,0,"iconspsp4",PAD_KEY(CIRCLE)},
        {JGE_BTN_MENU,   "{menu}",   "Start",    0,1,"padStart", PAD_KEY(START)},
        {JGE_BTN_CTRL,   "{ctrl}",   "Select",   2,1,"padSelect",PAD_KEY(SELECT)},
        {JGE_BTN_PREV,   "{prev}",   "L",        6,1,"padL",     PAD_KEY(LTRIGGER)},
        {JGE_BTN_NEXT,   "{next}",   "R",        8,1,"padR",     PAD_KEY(RTRIGGER)}
    };
#undef PAD_KEY
    const size_t buttonCount = sizeof(buttons)/sizeof(*buttons);

    const PadButton * bound(JButton action)
    {
#ifdef PSP
        JGE * engine = JGE::GetInstance();
        const PadButton * first = NULL;
        for (JGE::keybindings_it it=engine->KeyBindings_begin(); it!=engine->KeyBindings_end(); ++it)
        {
            if (it->second != action) continue;
            for (size_t i=0; i<buttonCount; ++i)
                if (buttons[i].key == it->first)
                {
                    if (buttons[i].standard == action) return &buttons[i];
                    if (!first) first = &buttons[i];
                    break;
                }
        }
        return first;
#else
        for (size_t i=0; i<buttonCount; ++i)
            if (buttons[i].standard == action) return &buttons[i];
        return NULL;
#endif
    }

    //1 for the left shoulder button of the PSP, 2 for the right one, 0 for another
    int shoulder(const PadButton * b)
    {
        return !b ? 0 : !strcmp(b->sprite, "padL") ? 1 : !strcmp(b->sprite, "padR") ? 2 : 0;
    }

    //x and y are its middle. At scale 1 it is 22 x 12
    void drawShoulder(int which, float x, float y, float scale, int alpha)
    {
        JQuadPtr q = WResourceManager::Instance()->RetrieveQuad("shoulder.png", (which - 1) * 64.0f, 0, 64, 32, which == 1 ? "shoulderL" : "shoulderR", RETRIEVE_MANAGE);
        if (!q.get()) return;
        q->SetHotSpot(32, 16);
        q->SetColor(ARGB(alpha, 255, 255, 255));
        JRenderer::GetInstance()->RenderQuad(q.get(), floorf(x + .5f), floorf(y + .5f), 0, scale * .5f, scale * .5f);
        q->SetColor(ARGB(255, 255, 255, 255));
    }

    //The character that stands for its picture in a text, 0 for Start and Select: they are words on the PSP too
    char symbol(const PadButton * b)
    {
        if (const int which = shoulder(b)) return (char) which;
        if (!b || b->y) return 0;
        return (char) (b->x < 6 ? 3 + b->x : 8 + b->x); //3 to 8, 14 and 15
    }

    //the pictures are dark grey: once more as light, or their signs are hard to see on a dark ground
    void drawPicture(JQuad * q, float x, float y, float scaleX, float scaleY)
    {
        JRenderer * renderer = JRenderer::GetInstance();
        renderer->RenderQuad(q, x, y, 0, scaleX, scaleY);
        renderer->SetTexBlend(BLEND_SRC_ALPHA, BLEND_ONE);
        renderer->RenderQuad(q, x, y, 0, scaleX, scaleY);
        renderer->SetTexBlend(BLEND_SRC_ALPHA, BLEND_ONE_MINUS_SRC_ALPHA);
    }

    void drawInText(int which, float x, float y, float height, float scale, PIXEL_TYPE color)
    {
        const int alpha = (color >> 24) & 0xFF;
        if (which > 2)
        {
            const int column = which < 9 ? which - 3 : which - 8;
            for (size_t i=0; i<buttonCount; ++i)
            {
                const PadButton& b = buttons[i];
                if (b.y || b.x != column) continue;
                JQuadPtr q = WResourceManager::Instance()->RetrieveQuad("iconspsp.png", b.x*32.0f, 0, 32, 32, b.sprite, RETRIEVE_MANAGE);
                if (!q.get()) return;
                q->SetHotSpot(16, 16);
                q->SetColor(ARGB(alpha, 255, 255, 255));
                const float size = MAX(.8f, scale) * .45f;
                drawPicture(q.get(), floorf(x + JLBFont::SYMBOL_WIDTH * scale / 2 + .5f), floorf(y + height * .42f + .5f), size, size);
                q->SetColor(ARGB(255, 255, 255, 255));
                return;
            }
            return;
        }
        drawShoulder(which, x + JLBFont::SHOULDER_WIDTH * scale / 2, y + height * .42f, MAX(.8f, scale), alpha);
    }
}

void ButtonHints::drawInTexts()
{
    JLBFont::sDrawSymbol = drawInText;
}

JQuadPtr ButtonHints::icon(JButton action)
{
    const PadButton * b = bound(action);
    if (!b) return JQuadPtr();
    const int width = b->y ? 64 : 32;
    JQuadPtr q = WResourceManager::Instance()->RetrieveQuad("iconspsp.png",b->x*32,b->y*32,width,32,b->sprite,RETRIEVE_MANAGE);
    if (q.get())
    {
        q->SetHotSpot(width/2,16);
        q->SetColor(ARGB(255,255,255,255));
    }
    return q;
}

void ButtonHints::draw(JButton action, float x, float y, float scale)
{
    if (const int which = shoulder(bound(action)))
    {
        drawShoulder(which, x, y, scale / .45f, 255);
        return;
    }
    JQuadPtr q = icon(action);
    if (q.get())
        drawPicture(q.get(), x, y, scale*32/q->mWidth, scale);
}

string ButtonHints::text(const char * message)
{
    return expand(_(message));
}

string ButtonHints::expand(string result)
{
    size_t pos = 0;
    while ((pos=result.find('{',pos)) != string::npos)
    {
        const size_t end = result.find('}',pos);
        if (end == string::npos) break;
        const string token = result.substr(pos,end-pos+1);
        JButton action = JGE_BTN_NONE;
        if (token == "{hand}" || token == "{phase}")
        {
            bool next = token == "{hand}";
            if (options[Options::REVERSETRIGGERS].number) next = !next;
            action = next ? JGE_BTN_NEXT : JGE_BTN_PREV;
        }
        else for (size_t i=0; i<buttonCount; ++i)
            if (token == buttons[i].token) { action = buttons[i].standard; break; }
        if (action == JGE_BTN_NONE) { pos = end+1; continue; }
        const PadButton * b = bound(action);
        string name = !b ? _("Unbound") : b->y ? b->label : _(b->label); //(what is written on the button is the same in every language)
        if (symbol(b) && JLBFont::sDrawSymbol)
            name = string(1, symbol(b));
        result.replace(pos,token.size(),name);
        pos += name.size();
    }
    return result;
}

#if defined(LINUX) || defined (IOS) || defined (ANDROID) || defined (SDL_CONFIG) || defined (QT_CONFIG)
const KeyRep& translateKey(LocalKeySym key)
{
    {
        map<const LocalKeySym, KeyRep>::iterator res;
        if ((res = fattable.find(key)) != fattable.end())
        return res->second;
    }

    char* str = NULL;

#if !defined(QT_CONFIG) && !defined(IOS) && !defined (SDL_CONFIG)
    str = XKeysymToString(key);
#elif defined (SDL_CONFIG)
    str = (char*)SDL_GetKeyName(key);
#elif defined (QT_CONFIG)
    static QByteArray name; //the text must be there when it is copied below
    name = QKeySequence(key).toString().toUtf8();
    str = name.data();
#endif
    if (!str)
    {
        str = NEW char[11];
        sprintf(str, "%lu", (long unsigned int)key);  //TODO: Wagic is not supposed to know that a key actually is an unsingned long, so this part should probably be platform specific (move to JGE ?)
    }
    const KeyRep k = make_pair(str, static_cast<JQuad*>(NULL));
    fattable[key] = k;
    return fattable[key];
}
#elif defined(WIN32)
const KeyRep& translateKey(LocalKeySym key)
{
    {
        map<const LocalKeySym, KeyRep>::iterator res;
        if ((res = fattable.find(key)) != fattable.end())
        return (res->second);
    }
    unsigned int sc = MapVirtualKey(key, 0);

    switch (key)
    {
        case VK_LEFT: case VK_UP: case VK_RIGHT: case VK_DOWN: // arrow keys
        case VK_PRIOR: case VK_NEXT: // page up and page down
        case VK_END: case VK_HOME:
        case VK_INSERT: case VK_DELETE:
        case VK_DIVIDE: // numpad slash
        case VK_NUMLOCK:
        {
            sc |= 0x100; // set extended bit
            break;
        }
    }

    char buf[256];
    memset(buf, 0, 256);

    string s;
    // Convert to ANSI string
    if (GetKeyNameTextA(sc << 16, buf, 256) > 0)
    s = buf;

    KeyRep k;
    if (0 == s.length())
    {
        char*str = NEW char[11];
        sprintf(str, "%d", key);
        k = make_pair(str, static_cast<JQuad*>(NULL));
    }
    else k = make_pair(s, static_cast<JQuad*>(NULL));
    fattable[key] = k;
    return fattable[key];

}
#else // PSP

const KeyRep& translateKey(LocalKeySym key)
{
    KeyRep& k = fattable[key];
    for (size_t i=0; i<buttonCount; ++i)
    {
        const PadButton& b = buttons[i];
        if (b.key != key) continue;
        k.first = b.y ? b.label : _(b.label);
        // The editor draws from the top left, independently of centred hints.
        k.second = WResourceManager::Instance()->RetrieveQuad("iconspsp.png", b.x*32,b.y*32,b.y?64:32,32,
            string("binding_")+b.sprite,RETRIEVE_NORMAL).get();
        return k;
    }
    k.first = _("Unknown button");
    k.second = NULL;
    return k;
}
#endif

const KeyRep& translateKey(JButton key) {
#ifdef PSP
  if (key == JGE_BTN_PREV || key == JGE_BTN_NEXT)
  {
    const bool reversed = options[Options::REVERSETRIGGERS].number != 0;
    KeyRep& entry = slimtable[key];
    if (key == JGE_BTN_PREV) entry.first = reversed ? _("Previous / Hand") : _("Previous / Phase");
    else entry.first = reversed ? _("Next / Phase") : _("Next / Hand");
    return entry;
  }
#endif
  {
    map<const JButton, KeyRep>::iterator res;
    if ((res = slimtable.find(key)) != slimtable.end())
      return res->second;
  }

  slimtable[JGE_BTN_NONE] =         make_pair(_("Delete this binding"),         static_cast<JQuad*>(NULL));
  slimtable[JGE_BTN_QUIT] =         make_pair(_("Quit"),                        static_cast<JQuad*>(NULL));
  slimtable[JGE_BTN_MENU] =         make_pair(_("Menu"),                        static_cast<JQuad*>(NULL));
  slimtable[JGE_BTN_CTRL] =         make_pair(_("Control"),                     static_cast<JQuad*>(NULL));
  slimtable[JGE_BTN_POWER] =        make_pair(_("Power"),                       static_cast<JQuad*>(NULL));
  slimtable[JGE_BTN_SOUND] =        make_pair(_("Sound"),                       static_cast<JQuad*>(NULL));
  slimtable[JGE_BTN_RIGHT] =        make_pair(_("Right"),                       static_cast<JQuad*>(NULL));
  slimtable[JGE_BTN_LEFT] =         make_pair(_("Left"),                        static_cast<JQuad*>(NULL));
  slimtable[JGE_BTN_UP] =           make_pair(_("Up"),                          static_cast<JQuad*>(NULL));
  slimtable[JGE_BTN_DOWN] =         make_pair(_("Down"),                        static_cast<JQuad*>(NULL));
  slimtable[JGE_BTN_OK] =           make_pair(_("Ok"),                          static_cast<JQuad*>(NULL));
  slimtable[JGE_BTN_CANCEL] =       make_pair(_("Cancel"),                      static_cast<JQuad*>(NULL));
  slimtable[JGE_BTN_PRI] =          make_pair(_("Primary"),                     static_cast<JQuad*>(NULL));
  slimtable[JGE_BTN_SEC] =          make_pair(_("Secondary"),                   static_cast<JQuad*>(NULL));
  slimtable[JGE_BTN_PREV] =         make_pair(_("Next phase/Previous item"),    static_cast<JQuad*>(NULL));
  slimtable[JGE_BTN_NEXT] =         make_pair(_("Open hand/Next item"),         static_cast<JQuad*>(NULL));
  slimtable[JGE_BTN_FULLSCREEN] =   make_pair(_("Fullscreen"),                  static_cast<JQuad*>(NULL));

#ifdef PSP
  slimtable[JGE_BTN_OK].first = _("Select / Confirm");
  slimtable[JGE_BTN_SEC].first = _("Back / Respond");
  slimtable[JGE_BTN_CANCEL].first = _("Card view / Cancel");
  slimtable[JGE_BTN_PRI].first = _("Switch / Special");
  slimtable[JGE_BTN_CTRL].first = _("Change group");
#endif
  return slimtable[key];
}
