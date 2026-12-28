#include "PrecompiledHeader.h"

#include "Subtypes.h"

Subtypes::Subtypes()
{
    //Add the more common types, so that they can be accessed through ints
    //these should be added in the same order as the enum defined in subtypes.h!!!
    find("Creature");
    find("Enchantment");
    find("Sorcery");
    find("Instant");
    find("Land");
    find("Artifact");
    find("Legendary");
    find("Snow");
    find("Basic");
    find("World");
    find("Equipment");
    find("Aura");
    find("Planeswalker");
    find("Kindred");
    find("Plane");
    find("Scheme");
    find("Vanguard");
    find("Dungeon");
    find("Emblem");
    find("Conspiracy");
    find("Background");
    find("Battle");
}

int Subtypes::find(string value, bool forceAdd)
{
    if (!value.size())
        return 0;

    for (size_t i = 0; i < value.size(); i++) //Poor man's camelcase. We assume strings we get are either Camelcased or lowercase
        if ((!i || value[i - 1] == '-') && value[i] >= 97 && value[i] <= 122) value[i] -= 32; //also Assembly-Worker
    map<string, int>::iterator it = values.find(value);
    if (it != values.end()) return it->second;
    if (!forceAdd) return 0;
    int id = (int) (valuesById.size() + 1);
    values[value] = id;
    valuesById.push_back(value);
    return id;
}

bool Subtypes::isNamed(int id, const string& name) const
{
    if (id <= 0 || (size_t) id > valuesById.size() || name.empty())
        return false;
    const string& type = valuesById[id - 1];
    if (type.size() != name.size())
        return false;
    const char first = (name[0] >= 97 && name[0] <= 122) ? (char) (name[0] - 32) : name[0]; //as in find
    return type[0] == first && !type.compare(1, string::npos, name, 1, string::npos);
}

// Adds a subtype to the list, and associated it with a parent type.
//The association can happen only once, a subtype is then definitely associated to its parent type.
// If you associate "goblin" to "creature", trying to associate "goblin" to "land" afterwards will fail. "goblin" will stay associated to its first parent.
int Subtypes::add(string value, unsigned int parentType)
{
    unsigned int subtype = find(value);
    if (parentType && isSubType(subtype))
    {
        if ((unsigned int)(subtypesToType.size()) < subtype + 1)
            subtypesToType.resize(1 + subtype * 2, 0); //multiplying by 2 to avoid resizing at every insertion
        subtypesToType[subtype] = parentType;
    }
    if (isSubType(subtype) && (parentType == TYPE_CREATURE))
    {
        if (value != "forest" && value != "Forest")
            //http://gatherer.wizards.com/Pages/Card/Details.aspx?multiverseid=136196
            //one creature with a land subtype exist, but the card has special ruling.
        {
            // Once is enough (the list was kept with a copy for every card, and sorted afterwards)
            const bool usualSpelling = subtype && value == valuesById[subtype - 1];
            if (inCreatureList.size() < subtype + 1)
                inCreatureList.resize(subtype * 2 + 1, 0);
            if (!usualSpelling || !inCreatureList[subtype])
                subtypesCreature.push_back(value);
            if (usualSpelling)
                inCreatureList[subtype] = 1;
        }
    }
    return subtype;
}

string Subtypes::find(unsigned int id)
{
    if (valuesById.size() < id || !id) return "";
    return valuesById[id - 1];
}

bool  Subtypes::isSubtypeOfType(unsigned int subtype, unsigned int type)
{
    if((size_t)subtype >= subtypesToType.size())
        return false;

    return (subtypesToType[subtype] == type);
}

bool Subtypes::isSuperType(unsigned int type)
{
    return (type == TYPE_BASIC || type == TYPE_WORLD || type == TYPE_SNOW || type == TYPE_LEGENDARY);
}

bool Subtypes::isType(unsigned int type)
{
    return (
        type == TYPE_CREATURE ||
        type == TYPE_ENCHANTMENT ||
        type == TYPE_SORCERY  ||
        type == TYPE_INSTANT ||
        type == TYPE_LAND  ||
        type == TYPE_ARTIFACT ||
        type == TYPE_PLANESWALKER  ||
        type == TYPE_KINDRED ||
        type == TYPE_PLANE ||
        type == TYPE_SCHEME ||
        type == TYPE_VANGUARD ||
        type == TYPE_DUNGEON ||
        type == TYPE_EMBLEM ||
        type == TYPE_CONSPIRACY ||
        type == TYPE_BACKGROUND ||
        type == TYPE_BATTLE
    );
}

bool Subtypes::isSubType(unsigned int type)
{
    return (!isSuperType(type) && !isType(type));
}

const vector<string>& Subtypes::getValuesById()
{
    return valuesById;
}

void Subtypes::sortSubTypes()
{
    sort(subtypesCreature.begin(),subtypesCreature.end());
    subtypesCreature.erase(unique(subtypesCreature.begin(),subtypesCreature.end()),subtypesCreature.end());
    return;
}

const vector<string>& Subtypes::getCreatureValuesById()
{
    sortSubTypes();
    return subtypesCreature;
}

