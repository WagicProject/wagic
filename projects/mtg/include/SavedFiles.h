#ifndef _SAVEDFILES_H_
#define _SAVEDFILES_H_

#include "JFileSystem.h"

#include <fstream>
#include <string>

/**
 A save is written beside the old one (".tmp") and then takes its place, so that a full memory card or a PSP that is
 switched off leaves one of the two whole. The PSP can't rename a file onto another one: the old one goes first, and if the
 power goes just then only the new one is there. finishAll looks for that when a profile is opened.
 */
namespace SavedFiles
{
    inline bool write(const std::string& file, const std::string& data)
    {
        JFileSystem * files = JFileSystem::GetInstance();
        const std::string beside = file + ".tmp";
        std::ofstream out;
        if (!files->openForWrite(out, beside))
            return false;
        out << data;
        out.close();
        std::string check;
        if (out.fail() || !files->readIntoString(beside, check) || check != data)
        {
            files->Remove(beside);
            return false;
        }
        return files->Rename(beside, file);
    }

    inline void finish(const std::string& file, const std::string& beside)
    {
        JFileSystem * files = JFileSystem::GetInstance();
        if (!files->FileExists(file) && files->FileExists(beside))
            files->Rename(beside, file);
    }

    inline void finishAll(const std::string& folder)
    {
        static const char * const kNames[] = { "collection.dat", "data.dat", "draft.txt", "winston.txt", "winston_next.txt", "trade.pending" };
        for (size_t i = 0; i < sizeof(kNames) / sizeof(kNames[0]); ++i)
            finish(folder + kNames[i], folder + kNames[i] + ".tmp");
        //a trade with a friend (CardTrade): the collection after it, or the one before it
        finish(folder + kNames[0], folder + "trade.next");
        finish(folder + kNames[0], folder + "trade.backup");
    }
}

#endif
