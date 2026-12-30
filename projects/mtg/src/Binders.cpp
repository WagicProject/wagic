#include "PrecompiledHeader.h"

#include "Binders.h"
#include "GameOptions.h"
#include <JFileSystem.h>

namespace
{
    const char * kFile = "binders.dat";
    const size_t kMaxNewCards = 400;

    void writeInts(std::ofstream& file, const char * key, const vector<int>& values)
    {
        file << key << "=";
        for (size_t i = 0; i < values.size(); ++i)
            file << (i ? "," : "") << values[i];
        file << "\n";
    }

    void readInts(const string& text, vector<int>& values)
    {
        size_t start = 0;
        while (start < text.size())
        {
            size_t end = text.find(',', start);
            if (end == string::npos) end = text.size();
            int value = atoi(text.substr(start, end - start).c_str());
            if (value) values.push_back(value);
            start = end + 1;
        }
    }
}

bool Binder::has(int cardId) const
{
    return std::find(cards.begin(), cards.end(), cardId) != cards.end();
}

void Binder::toggle(int cardId)
{
    vector<int>::iterator it = std::find(cards.begin(), cards.end(), cardId);
    if (it != cards.end())
        cards.erase(it);
    else
        cards.push_back(cardId);
}

void BinderData::load()
{
    binders.clear();
    paidSets.clear();
    newCards.clear();
    look = 1; //"Old library", until the player chooses another

    string contents;
    if (!JFileSystem::GetInstance()->readIntoString(options.profileFile(kFile), contents))
        return;

    std::stringstream stream(contents);
    string line;
    while (std::getline(stream, line))
    {
        while (line.size() && (line[line.size() - 1] == '\r' || line[line.size() - 1] == ' '))
            line.erase(line.size() - 1);
        if (line == "[binder]")
        {
            if (binders.size() < kMaxBinders) binders.push_back(Binder());
            continue;
        }
        size_t equal = line.find('=');
        if (equal == string::npos) continue;
        const string key = line.substr(0, equal), value = line.substr(equal + 1);
        if (key == "paid")
        {
            size_t start = 0;
            while (start < value.size())
            {
                size_t end = value.find(',', start);
                if (end == string::npos) end = value.size();
                if (end > start) paidSets.push_back(value.substr(start, end - start));
                start = end + 1;
            }
        }
        else if (key == "new")
            readInts(value, newCards);
        else if (key == "look")
            look = atoi(value.c_str());
        else if (binders.size())
        {
            Binder& binder = binders.back();
            if (key == "name") binder.name = value.substr(0, kMaxNameLength);
            else if (key == "color") binder.color = atoi(value.c_str());
            else if (key == "picture") binder.picture = atoi(value.c_str());
            else if (key == "cards") readInts(value, binder.cards);
        }
    }
}

void BinderData::save() const
{
    std::ofstream file;
    if (!JFileSystem::GetInstance()->openForWrite(file, options.profileFile(kFile)))
        return;

    file << "paid=";
    for (size_t i = 0; i < paidSets.size(); ++i)
        file << (i ? "," : "") << paidSets[i];
    file << "\n";
    writeInts(file, "new", newCards);
    file << "look=" << look << "\n";
    for (size_t i = 0; i < binders.size(); ++i)
    {
        file << "[binder]\n" << "name=" << binders[i].name << "\n" << "color=" << binders[i].color << "\n";
        if (binders[i].picture)
            file << "picture=" << binders[i].picture << "\n";
        writeInts(file, "cards", binders[i].cards);
    }
    file.close();
}

bool BinderData::isPaid(const string& set) const
{
    return std::find(paidSets.begin(), paidSets.end(), set) != paidSets.end();
}

bool BinderData::isNew(int cardId) const
{
    return std::find(newCards.begin(), newCards.end(), cardId) != newCards.end();
}

bool BinderData::clearNew(int cardId)
{
    vector<int>::iterator it = std::find(newCards.begin(), newCards.end(), cardId);
    if (it == newCards.end()) return false;
    newCards.erase(it);
    return true;
}

string BinderData::properName(const string& typed)
{
    string name;
    for (size_t i = 0; i < typed.size() && name.size() < kMaxNameLength; ++i)
        if (typed[i] >= ' ' && typed[i] != '=') name += typed[i];
    while (name.size() && name[name.size() - 1] == ' ')
        name.erase(name.size() - 1);
    return name;
}

int BinderData::rewardFor(int cardsInSet)
{
    //About what a few won duels pay: a nice surprise, not a way to get rich
    return std::min(3000, 500 + 5 * cardsInSet);
}

void BinderData::noteNewCards(const vector<int>& cardIds)
{
    if (cardIds.empty()) return;
    BinderData data;
    data.load();
    for (size_t i = 0; i < cardIds.size(); ++i)
        if (!data.isNew(cardIds[i]))
            data.newCards.push_back(cardIds[i]);
    if (data.newCards.size() > kMaxNewCards)
        data.newCards.erase(data.newCards.begin(), data.newCards.end() - kMaxNewCards);
    data.save();
}
