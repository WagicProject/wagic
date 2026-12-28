#include "PrecompiledHeader.h"

#include "WonDeck.h"
#include "Binders.h"
#include "DeckBoxes.h"
#include "DeckManager.h"
#include "GameOptions.h"
#include "MTGDeck.h"
#include "PlayerData.h"
#include "Translate.h"

namespace
{
    string deckFile(int number)
    {
        std::ostringstream name;
        name << "deck" << number << ".txt";
        return options.profileFile(name.str(), "", false);
    }

    void replace(vector<string>& ids, const map<int, int>& others)
    {
        for (size_t i = 0; i < ids.size(); ++i)
        {
            const map<int, int>::const_iterator other = others.find(atoi(ids[i].c_str()));
            if (other == others.end())
                continue;
            std::ostringstream id;
            id << other->second;
            ids[i] = id.str();
        }
    }

    //The cards of the deck and those that lie beside it
    void gather(MTGDeck * deck, MTGDeck& all)
    {
        all.add(deck);
        const vector<string> * beside[] = { &deck->Sideboard, &deck->CommandZone, &deck->DungeonZone };
        for (int zone = 0; zone < 3; ++zone)
            for (size_t i = 0; i < beside[zone]->size(); ++i)
                all.add(atoi((*beside[zone])[i].c_str()));
    }

    //A printing of this card that is no token. 0: there is none
    int cardNamed(const string& name)
    {
        const map<int, MTGCard *>& cards = MTGCollection()->collection;
        for (map<int, MTGCard *>::const_iterator it = cards.upper_bound(0); it != cards.end(); ++it)
            if (it->second->data && it->second->getRarity() != Constants::RARITY_T && it->second->data->getName() == name)
                return it->first;
        return 0;
    }

    //Of a card with several printings the one that the player already has (the one with the most copies) takes the place of the
    //one in the deck; of a card that is new for the player, one printing for the whole deck. Not for basic lands: everybody has
    //them with many pictures, and those of a deck belong to it. fresh: the cards that are new for the player
    void followCollection(MTGDeck * deck, MTGDeck * owned, vector<int>& fresh)
    {
        map<string, int> known; //name, card
        for (map<int, int>::iterator it = owned->cards.begin(); it != owned->cards.end(); ++it)
        {
            MTGCard * card = owned->getCardById(it->first);
            if (it->second <= 0 || !card || !card->data || card->getId() <= 0 || card->getRarity() == Constants::RARITY_T)
                continue;
            int& best = known[card->data->getName()];
            if (!best || owned->cards[best] < it->second)
                best = it->first;
        }

        MTGDeck all(MTGCollection());
        gather(deck, all);
        map<int, int> others; //card, the one in its place
        for (map<int, int>::iterator it = all.cards.begin(); it != all.cards.end(); ++it)
        {
            MTGCard * card = all.getCardById(it->first);
            const bool token = it->first < 0; //the deck only gave a name, and a token has it too: the player gets the card
            if (!card || !card->data || (card->getRarity() == Constants::RARITY_T && !token))
                continue;
            map<string, int>::iterator other = known.find(card->data->getName());
            if (token && other == known.end())
            {
                const int real = cardNamed(card->data->getName());
                if (!real)
                    continue;
                fresh.push_back(real);
                other = known.insert(make_pair(card->data->getName(), real)).first;
            }
            if (other == known.end())
            {
                known[card->data->getName()] = it->first;
                fresh.push_back(it->first);
                continue;
            }
            const map<int, int>::iterator own = owned->cards.find(it->first);
            if (card->getRarity() != Constants::RARITY_L && other->second != it->first && (own == owned->cards.end() || own->second <= 0))
                others[it->first] = other->second;
        }

        for (map<int, int>::iterator it = others.begin(); it != others.end(); ++it)
        {
            const map<int, int>::iterator had = deck->cards.find(it->first);
            const int copies = had == deck->cards.end() ? 0 : had->second;
            for (int i = 0; i < copies; ++i)
            {
                deck->remove(it->first);
                deck->add(it->second);
            }
            deck->cards.erase(it->first); //not as a card of which there are 0
        }
        replace(deck->Sideboard, others);
        replace(deck->CommandZone, others);
        replace(deck->DungeonZone, others);
    }

    //A deck becomes the player's, and all is saved. False: nothing was changed. The cards may become other printings (WonDeck.h).
    //all: every card they got, also those beside the deck (sideboard, commanders, dungeons)
    bool giveDeck(MTGDeck * deck, PlayerData * player, MTGDeck& all)
    {
        if (!deck || !player || !player->collection)
            return false;
        vector<int> fresh;
        followCollection(deck, player->collection, fresh);

        int number = 1;
        while (fileExists(deckFile(number).c_str()))
            ++number;
        const string file = deckFile(number);
        if (!deck->save(file, false, deck->meta_name, deck->meta_desc))
            return false;
        //there may have been a deck with this number before
        DeckBoxes::forget(number, false);
        DeckManager::GetInstance()->DeleteMetaData(file, false);
        gather(deck, all); //also what lies beside it: the deck editor takes out the cards that the player does not own
        player->collection->add(&all);
        if (!player->save())
        {
            for (map<int, int>::iterator it = all.cards.begin(); it != all.cards.end(); ++it)
                for (int i = 0; i < it->second; ++i)
                    player->collection->remove(it->first);
            JFileSystem::GetInstance()->Remove(file);
            return false;
        }
        BinderData::noteNewCards(fresh);
        return true;
    }
}

int giveCopyOf(const string& opponentFile, PlayerData * player)
{
    MTGDeck deck(opponentFile, MTGCollection());
    if (!deck.totalCards())
        return 0;
    deck.meta_desc = _("You won this deck from a challenger."); //theirs is a threat, or tells what to win against them
    MTGDeck all(MTGCollection());
    return giveDeck(&deck, player, all) ? all.totalCards() : 0;
}
