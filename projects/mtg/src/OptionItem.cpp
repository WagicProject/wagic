#include "PrecompiledHeader.h"
#include "MenuSound.h"

#include "OptionItem.h"
#include "PlayerData.h"
#include "Translate.h"
#include "Subtypes.h"
#include "TranslateKeys.h"
#include "StyleManager.h"
#include <dirent.h>
#include "MenuSheet.h"

//OptionItem
OptionItem::OptionItem(int _id, string _displayValue) :
    WGuiItem(_displayValue)
{
    id = _id;
    mFocus = false;
}

//OptionInteger
void OptionInteger::Render()
{
    char buf[32];
    string text;
    if (maxValue == 1)
        text = _((value != 0) != reversed ? "Yes" : "No");
    else if (value == defValue && strDefault.size())
        text = _(strDefault);
    else
    {
        sprintf(buf, "%i", value);
        text = buf;
    }
    renderLine(_(displayValue), text);
}

//The arrows stop at the ends; the button that chooses goes round
bool OptionInteger::CheckUserInput(JButton key)
{
    if (!mFocus || (key != JGE_BTN_LEFT && key != JGE_BTN_RIGHT))
        return OptionItem::CheckUserInput(key);
    const int before = value;
    if (maxValue - minValue == 1)
        updateValue();
    else
        value = MAX(minValue, MIN(maxValue, value + (key == JGE_BTN_RIGHT ? increment : -increment)));
    MenuSound::moved(before, value, MenuSound::CHANGE);
    return true;
}

OptionInteger::OptionInteger(int _id, string _displayValue, int _maxValue, int _increment, int _defV, string _sDef, int _minValue) :
    OptionItem(_id, _displayValue)
{
    defValue = _defV;
    strDefault = _sDef;
    maxValue = _maxValue;
    minValue = _minValue;
    increment = _increment;
    reversed = false;
    value = ::options[id].number;
    x = 0;
    y = 0;
}

void OptionInteger::setData()
{
    if (id != INVALID_OPTION)
        options[id] = GameOption(value);
}

//Option Select
void OptionSelect::initSelections()
{
    //Find currently active bit in the list.
    for (size_t i = 0; i < selections.size(); ++i)
        if (selections[i] == options[id].str)
            value = i;
}

void OptionSelect::Entering(JButton key)
{
    OptionItem::Entering(key);
    prior_value = value;
}

void OptionSelect::Render()
{
    renderLine(_(displayValue), value < selections.size() ? _(selections[value]) : _("Unset"));
}

bool OptionSelect::CheckUserInput(JButton key)
{
    if (mFocus && Selectable() && (key == JGE_BTN_LEFT || key == JGE_BTN_RIGHT))
    {
        if (key == JGE_BTN_LEFT) //one before the one before, and one on
            value = (value + selections.size() * 2 - 2) % selections.size();
        MenuSound::play(MenuSound::CHANGE);
        updateValue();
        return true;
    }
    return OptionItem::CheckUserInput(key);
}

void OptionSelect::setData()
{
    if (id == INVALID_OPTION)
        return;

    if (value < selections.size())
        options[id] = GameOption(selections[value]);
}
bool OptionSelect::Selectable()
{
    return (selections.size() > 1);
}

void OptionSelect::addSelection(string s)
{
    selections.push_back(s);
}

//OptionProfile
const string OptionProfile::DIRTESTER = "collection.dat";
OptionProfile::OptionProfile(GameApp * _app, JGuiListener * jgl) :
    OptionDirectory("profiles/", Options::ACTIVE_PROFILE, "Profile", DIRTESTER)
{
    app = _app;
    listener = jgl;
    addSelection("Default");
    sort(selections.begin(), selections.end());
    mFocus = false;
    initSelections();
}
;

void OptionProfile::initSelections()
{
    OptionSelect::initSelections();
    initialValue = value;
}

void OptionProfile::addSelection(string s)
{
    OptionDirectory::addSelection(s);

    //Check how many options... if 1, we're not selectable.
    if (selections.size() > 1)
        canSelect = true;
    else
        canSelect = false;

}

void OptionProfile::updateValue()
{
    value++;
    if (value > selections.size() - 1)
        value = 0;
    preview = "";
}

void OptionProfile::Reload()
{
    OptionDirectory::Reload();
    preview = "";
}

void OptionProfile::populate()
{
    string temp = options[Options::ACTIVE_PROFILE].str;
    if (value >= selections.size())
    { //TODO fail gracefully.
        return;
    }
    options[Options::ACTIVE_PROFILE].str = selections[value];
    PlayerData * pdata = NEW PlayerData(MTGCollection());

    int unlocked = 0, sets = setlist.size();
    std::string contents;
    if (JFileSystem::GetInstance()->readIntoString(options.profileFile(PLAYER_SETTINGS), contents))
    {
        std::stringstream stream(contents);
        std::string s;
        while (std::getline(stream, s))
        {
            if (s.substr(0, 9) == "unlocked_")
                unlocked++;
        }
    }

    options[Options::ACTIVE_PROFILE] = temp;

    char buf[512], format[512];
    sprintf(format, "%s\n%s\n%s\n", _("Credits: %i").c_str(), _("Cards: %i").c_str(), _("Sets: %i (of %i)").c_str());
    sprintf(buf, format, pdata->credits, pdata->collection->totalCards(), unlocked, sets);
    preview = buf;

    SAFE_DELETE(pdata);
}

void OptionProfile::renderInfo(float infoX, float infoY, float infoWidth)
{
    if (preview.empty())
        populate(); //the collection is read: only when it is looked at
    if (value >= selections.size())
        return;
    const string folder = selections[value] == "Default" ? "player" : "profiles/" + selections[value];
    JQuadPtr avatar = WResourceManager::Instance()->RetrieveTempQuad(folder + "/avatar.jpg", TEXTURE_SUB_EXACT);
    if (avatar)
    {
        JRenderer::GetInstance()->RenderQuad(avatar.get(), infoX, infoY);
        infoY += avatar->mHeight + 6;
    }
    PanelLook::paragraph(preview, infoX, infoY, infoWidth);
}

void OptionProfile::Entering(JButton)
{
    mFocus = true;
    initialValue = value;
}

void OptionProfile::confirmChange(bool confirmed)
{
    if (initialValue >= selections.size())
        return;

    int result;

    if (confirmed)
        result = value;
    else
        result = initialValue;

    options[Options::ACTIVE_PROFILE] = selections[result];
    if (confirmed && value == initialValue)
        return; //still the same one: nothing to load
    value = result;
    preview = "";
    if (listener && confirmed)
    {
        listener->ButtonPressed(-102, 5);
        initialValue = value;
    }
    return;
}

//OptionThemeStyle
OptionThemeStyle::OptionThemeStyle(string _displayValue) :
    OptionSelect(Options::GUI_STYLE, _displayValue)
{
    Reload();
    initSelections();
}

bool OptionThemeStyle::Visible()
{
    return (selections.size() > 1);
}

void OptionThemeStyle::confirmChange(bool)
{
    options.getStyleMan()->determineActive(NULL, NULL);
}

void OptionThemeStyle::Reload()
{
    selections.clear();
    addSelection("Dynamic");
    map<string, WStyle*>::iterator it;

    StyleManager * sm = options.getStyleMan();
    for (it = sm->styles.begin(); it != sm->styles.end(); it++)
        addSelection(it->first);
}
//OptionLanguage
OptionLanguage::OptionLanguage(string _displayValue) :
    OptionSelect(Options::LANG, _displayValue)
{
    Reload();
    initSelections();
}
;

void OptionLanguage::setData()
{
    if (id == INVALID_OPTION)
        return;

    if (value < selections.size() && options[id].str != actual_data[value])
    {
        options[id] = GameOption(actual_data[value]);
        Translator::EndInstance();
        Translator::GetInstance()->init();
        Translator::GetInstance()->tempValues.clear();
    }
}

void OptionLanguage::confirmChange(bool confirmed)
{
    if (!confirmed)
        value = prior_value;
    else
    {
        setData();
        if (Changed())
        {
            options[id] = GameOption(actual_data[value]);
            Translator::EndInstance();
            Translator::GetInstance()->init();
            Translator::GetInstance()->tempValues.clear();
        }
        prior_value = value;
    }
}

void OptionLanguage::Reload()
{

    //the names of the languages are inside their files: those are opened once, and remembered
    static vector<pair<string, string> > known;
    for (size_t i = 0; i < known.size(); ++i)
        addSelection(known[i].first, known[i].second);
    if (known.size())
    {
        initSelections();
        return;
    }
    vector<string> langFiles = JFileSystem::GetInstance()->scanfolder("lang/");
    for (size_t i = 0; i < langFiles.size(); ++i)
    {
        izfstream file;
        string filePath = "lang/";
        filePath.append(langFiles[i]);
        if (! JFileSystem::GetInstance()->openForRead(file, filePath))
            continue;

        string s;
        string lang;

        if (std::getline(file, s))
        {
            if (!s.size())
            {
                lang = "";
            }
            else
            {
                if (s[s.size() - 1] == '\r')
                    s.erase(s.size() - 1); //Handle DOS files
                size_t found = s.find("#LANG:");
                if (found != 0)
                    lang = "";
                else
                    lang = s.substr(6);
            }
        }
        file.close();

        if (lang.size())
        {
            string filen = langFiles[i];
            addSelection(filen.substr(0, filen.size() - 4), lang);
            known.push_back(make_pair(filen.substr(0, filen.size() - 4), lang));
        }
    }
    initSelections();
}

void OptionLanguage::addSelection(string s, string show)
{
    selections.push_back(show);
    actual_data.push_back(s);
}

void OptionLanguage::initSelections()
{
    //Find currently active bit in the list.
    for (size_t i = 0; i < actual_data.size(); i++)
    {
        //"EN" and "en" are the same file on the memory card. Without this the first one of the list, Chinese, was taken and saved
        string known = actual_data[i], active = options[id].str;
        toLower(known);
        toLower(active);
        if (known == active)
            value = i;
    }
}

bool OptionLanguage::Visible()
{
    if (selections.size() > 1)
        return true;
    return false;
}

bool OptionLanguage::Selectable()
{
    if (selections.size() > 1)
        return true;
    return false;
}

//OptionDirectory
void OptionDirectory::Reload()
{
    vector<string> subfolders = JFileSystem::GetInstance()->scanfolder(root);
    for (size_t i = 0; i < subfolders.size(); ++i)
    {
        string filename = root + "/" + subfolders[i] + "/" + type;
        if (!JFileSystem::GetInstance()->FileExists(filename))
            continue;
        if (find(selections.begin(), selections.end(), subfolders[i]) == selections.end())
            addSelection(subfolders[i]);
    }
    initSelections();
}

OptionDirectory::OptionDirectory(string root, int id, string displayValue, string type) :
    OptionSelect(id, displayValue), root(root), type(type)
{
    vector<string> subfolders = JFileSystem::GetInstance()->scanfolder(root);
    
    for (size_t i = 0; i < subfolders.size(); ++i)
    {
        string subfolder = subfolders[i].substr(0, subfolders[i].length());
        if(subfolder[subfolders[i].length()-1] == '/')
        subfolder = subfolders[i].substr(0, subfolders[i].length() - 1); //remove trailing "/" 
        vector<string> path;
        path.push_back(root);
        path.push_back(subfolder);
        string filePath = buildFilePath(path, type);
        if (JFileSystem::GetInstance()->FileExists(filePath))
            addSelection(subfolder);
    }
    initSelections();
}

const string OptionTheme::DIRTESTER = "preview.png";
OptionTheme::OptionTheme(OptionThemeStyle * style) :
    OptionDirectory("themes", Options::ACTIVE_THEME, "Theme", DIRTESTER)
{
    addSelection("Default");
    sort(selections.begin(), selections.end());
    initSelections();
    mFocus = false;
    bChecked = false;
    ts = style;
    mLoaded = options[Options::ACTIVE_THEME].str;
}

JQuadPtr OptionTheme::getImage()
{
    char buf[512];
    string val = selections[value];
    if (val == "Default")
        sprintf(buf, "graphics/preview.png");
    else
        sprintf(buf, "themes/%s/preview.png", val.c_str());
    string filename = buf;
    return WResourceManager::Instance()->RetrieveTempQuad(filename, TEXTURE_SUB_EXACT);
}

void OptionTheme::updateValue()
{
    OptionDirectory::updateValue();
    bChecked = false;
}

void OptionTheme::renderInfo(float infoX, float infoY, float infoWidth)
{
    char buf[512];
    if (!bChecked)
    {
        author = "";
        bChecked = true;
        if (selections[value] == "Default")
            sprintf(buf, "%s", "graphics/themeinfo.txt");
        else
            sprintf(buf, "themes/%s/themeinfo.txt", selections[value].c_str());
        string contents;
        if (JFileSystem::GetInstance()->readIntoString(buf, contents))
        {
            std::stringstream stream(contents);
            string temp;
            std::getline(stream, temp);
            for (unsigned int x = 0; x < 17 && x < temp.size(); x++)
            {
                if (isprint(temp[x])) //Clear stuff that breaks mFont->DrawString, cuts to 16 chars.
                    author += temp[x];
            }
        }
    }
    JQuadPtr picture = getImage();
    if (picture)
    {
        const float scale = infoWidth / picture->mWidth;
        JRenderer::GetInstance()->RenderQuad(picture.get(), infoX, infoY, 0, scale, scale);
        infoY += picture->mHeight * scale + 6;
    }
    if (author.size())
    {
        snprintf(buf, sizeof(buf), _("Artist: %s").c_str(), author.c_str());
        PanelLook::write(buf, infoX, infoY, 1, PanelLook::grey(), JGETEXT_LEFT, infoWidth);
    }
}

bool OptionTheme::Visible()
{
    if (selections.size() <= 1)
        return false;

    return true;
}

void OptionTheme::confirmChange(bool confirmed)
{
    bChecked = false;
    if (!confirmed)
        value = prior_value;
    else
    {
        setData();
        prior_value = value;
        //Saving the options comes through here too, whatever was changed: all the pictures were loaded again, twice (3 s)
        if (options[Options::ACTIVE_THEME].str == mLoaded)
            return;
        mLoaded = options[Options::ACTIVE_THEME].str;
        options.getStyleMan()->loadRules();
        options.getStyleMan()->determineActive(NULL, NULL);
        if (ts)
            ts->Reload();

        WResourceManager::Instance()->Refresh(); //Update images
    }
}

OptionKey::OptionKey(GameStateOptions* g, LocalKeySym from, JButton to) :
    WGuiItem(""), from(from), to(to), grabbed(false), g(g), btnMenu(NULL)
{
}

void OptionKey::Update(float dt)
{
    if (btnMenu)
        btnMenu->Update(dt);
}
void OptionKey::Render()
{
    using namespace PanelLook;
    if (LOCAL_KEY_NONE == from)
    {
        renderLine(_("New binding..."));
        return;
    }
    JRenderer * renderer = JRenderer::GetInstance();
    const float top = y + 3, line = y + 4;
    const KeyRep& rep = translateKey(from);
    if (rep.second)
        renderer->RenderQuad(rep.second, x + 14, top, 0, 16.0f / rep.second->mHeight, 16.0f / rep.second->mHeight);
    else
        write(rep.first, x + 14, line, 1.15f, MenuSheet::ink(mFocus), JGETEXT_LEFT, width / 2 - 20);
    const KeyRep& rep2 = translateKey(to);
    if (rep2.second)
    {
        const float ratio = 16.0f / rep2.second->mHeight;
        renderer->RenderQuad(rep2.second, x + width - ratio * rep2.second->mWidth - 14, top, 0, ratio, ratio);
    }
    else
        write(rep2.first, x + width - 14, line, 1.15f, mFocus ? gold() : grey(), JGETEXT_RIGHT, width / 2 - 20);
}

bool OptionKey::CheckUserInput(JButton key)
{
    if (btnMenu)
        return btnMenu->CheckUserInput(key);
    if (JGE_BTN_OK == key)
    {
        grabbed = true;
        g->GrabKeyboard(this);
        return true;
    }
    return false;
}

static const JButton btnList[] =
{
                JGE_BTN_MENU,
                JGE_BTN_CTRL,
                JGE_BTN_RIGHT,
                JGE_BTN_LEFT,
                JGE_BTN_UP,
                JGE_BTN_DOWN,
                JGE_BTN_OK,
                JGE_BTN_CANCEL,
                JGE_BTN_PRI,
                JGE_BTN_SEC,
                JGE_BTN_PREV,
                JGE_BTN_NEXT,
#ifdef LINUX
                JGE_BTN_FULLSCREEN,
#endif
                JGE_BTN_NONE
};

void OptionKey::KeyPressed(LocalKeySym key)
{
    from = key;
    g->UngrabKeyboard(this);
    grabbed = false;

    btnMenu = NEW SimpleMenu(JGE::GetInstance(), WResourceManager::Instance(), 0, this, Fonts::MENU_FONT, 80, 10);
    for (int i = sizeof(btnList) / sizeof(btnList[0]) - 1; i >= 0; --i)
    {
        const KeyRep& rep = translateKey(btnList[i]);
        btnMenu->Add(i, rep.first.c_str());
    }
}
bool OptionKey::isModal()
{
    return grabbed || btnMenu;
}

void OptionKey::Overlay()
{
    if (grabbed)
    {
        SimpleMenu::RenderPanel(90, 110, SCREEN_WIDTH_F - 180, 48);
        PanelLook::write(_("Press a key to associate."), SCREEN_WIDTH_F / 2, 126, 1.2f, PanelLook::white(), JGETEXT_CENTER, SCREEN_WIDTH_F - 200);
    }
    else if (btnMenu)
        btnMenu->Render();
}

void OptionKey::ButtonPressed(int, int controlId)
{
    if (controlId >= 0 && controlId < (int) (sizeof(btnList) / sizeof(btnList[0]))) //not when the menu was left without a choice
        to = btnList[controlId];
    SAFE_DELETE(btnMenu);
    btnMenu = NULL;
}

bool OptionKey::Visible()
{
    return JGE_BTN_NONE != to || LOCAL_KEY_NONE == from || btnMenu != NULL;
}

bool OptionKey::Selectable()
{
    return JGE_BTN_NONE != to || LOCAL_KEY_NONE == from || btnMenu != NULL;
}
