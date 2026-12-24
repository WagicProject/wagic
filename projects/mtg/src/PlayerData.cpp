#include "PrecompiledHeader.h"

#include "PlayerData.h"
#include "SavedFiles.h"

#include <stdio.h>

PlayerData::PlayerData()
{
    init();
}

PlayerData::PlayerData(MTGAllCards * allcards)
{
    init();

    //COLLECTION
    if (allcards) collection = NEW MTGDeck(options.profileFile(PLAYER_COLLECTION).c_str(), allcards);
}

void PlayerData::init()
{
    collection = NULL;

    //CREDITS
    credits = 3000; //Default value

    std::string contents;
    if (JFileSystem::GetInstance()->readIntoString(options.profileFile(PLAYER_SAVEFILE), contents))
    {
        std::stringstream stream(contents);
        std::string s;
        if (std::getline(stream, s))
        {
            credits = atoi(s.c_str());
        }
        else
        {
            //TODO error management
        }

        //Story Saves
        while (std::getline(stream, s))
        {
            if (!s.size()) continue;
            if (s[s.size() - 1] == '\r') s.erase(s.size() - 1); //Handle DOS files
            if (s.size() && s[0] == '#') continue;
            size_t i = s.find_first_of("=");
            if (i == string::npos) continue;

            string key = s.substr(0, i);
            string value = s.substr(i + 1);
            if (key.size() < 3) continue;

            if (key[0] != 's') continue;
            key = key.substr(2);
            storySaves[key] = value;
        }
    }

    taskList = NEW TaskList(options.profileFile(PLAYER_TASKS).c_str());
}

int PlayerData::save()
{
    std::ostringstream file;
    file << credits << "\n";

    //Story Saves
    for (map<string, string>::iterator it = storySaves.begin(); it != storySaves.end(); ++it)
        file << "s " << it->first << "=" << it->second << "\n";

    bool saved = SavedFiles::write(options.profileFile(PLAYER_SAVEFILE), file.str());
    if (collection && !collection->save())
        saved = false;
    taskList->save();
    return saved ? 1 : 0;
}

PlayerData::~PlayerData()
{
    SAFE_DELETE(collection);
    SAFE_DELETE(taskList);
}
