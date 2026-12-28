#include "PrecompiledHeader.h"

#include "DeckBoxes.h"
#include "DeckMetaData.h"
#include "GameOptions.h"
#include "MTGDeck.h"
#include "ManaCost.h"

#include <algorithm>
#include <set>

namespace
{
    const char * const kFile = "deck_boxes.txt";
    const char * const kStart = "deckbox_";
    const char * const kBoxNames[] = { "Leather", "Painted", "Open box", "Full picture" };
    const char * const kBoxFiles[] = { "leather", "painted", "open", "wrap" };
    const char * const kColourNames[] = { "White", "Blue", "Black", "Red", "Green", "Gold", "Steel", "Purple" };
    const char * const kColourFiles[] = { "white", "blue", "black", "red", "green", "gold", "steel", "purple" };

    struct Known
    {
        int colour, card;
    };
    map<int, string> gChosen;
    map<string, Known> gKnown; //what is automatic for each deck, once its file was read

    void write()
    {
        std::ofstream file;
        if (!JFileSystem::GetInstance()->openForWrite(file, options.profileFile(kFile)))
            return;
        for (map<int, string>::const_iterator it = gChosen.begin(); it != gChosen.end(); ++it)
            file << it->first << " " << it->second << "\n";
        file.close();
    }

    int placeOf(const string& word, const char * const * words, int count)
    {
        for (int i = 0; i < count; ++i)
            if (word == words[i])
                return i;
        return -1;
    }

    int rank(MTGCard * card)
    {
        switch (card->getRarity())
        {
        case Constants::RARITY_M: return 5;
        case Constants::RARITY_R: return 4;
        case Constants::RARITY_S: return 3;
        case Constants::RARITY_U: return 2;
        case Constants::RARITY_C: return 1;
        }
        return 0;
    }

    //Creatures, then the other cards, then lands; the rarest first, of those the most expensive
    bool better(int a, int b)
    {
        MTGCard * one = MTGCollection()->getCardById(a), * two = MTGCollection()->getCardById(b);
        const int kindOne = one->data->isCreature() ? 0 : one->data->isLand() ? 2 : 1;
        const int kindTwo = two->data->isCreature() ? 0 : two->data->isLand() ? 2 : 1;
        if (kindOne != kindTwo && (kindOne == 0 || kindTwo == 0))
            return kindOne < kindTwo;
        if (rank(one) != rank(two))
            return rank(one) > rank(two);
        if (kindOne != kindTwo)
            return kindOne < kindTwo;
        const int costOne = one->data->getManaCost()->getConvertedCost(), costTwo = two->data->getManaCost()->getConvertedCost();
        return costOne != costTwo ? costOne > costTwo : a < b;
    }

    // ------------------------------------------------------------------ drawing
    // The box is 66 wide, 88 high and 27 deep, on a picture of 100x128
    struct Frame
    {
        float x, y, scale;

        void at(float across, float down, float deep, float& px, float& py) const
        {
            const float t = 250 / (deep + 250);
            px = x + (137 + (across - 128) * t) * scale;
            py = y + (-56 + (down + 88) * t) * scale;
        }
    };

    //A part of a picture on a face of the box that is not seen from the front. Corners: top left, top right, bottom right, bottom left
    void slanted(JTexture * texture, float x, float y, float width, float height, const float * corners, PIXEL_TYPE color)
    {
        static const int order[4] = { 3, 2, 1, 0 }; //the renderer starts at the bottom left
        JQuad quad(texture, x, y, width, height);
        VertexColor points[4];
        for (int i = 0; i < 4; ++i)
        {
            points[i].x = corners[order[i] * 2];
            points[i].y = corners[order[i] * 2 + 1];
            points[i].z = 0;
            points[i].color = color;
        }
        JRenderer::GetInstance()->RenderQuad(&quad, points);
    }

    void upright(const Frame& frame, JTexture * texture, float x, float y, float width, float height,
                 float left, float top, float right, float bottom, float deep, PIXEL_TYPE color)
    {
        float x0, y0, x1, y1;
        frame.at(left, top, deep, x0, y0);
        frame.at(right, bottom, deep, x1, y1);
        JQuad quad(texture, x, y, width, height);
        quad.SetColor(color);
        JRenderer::GetInstance()->RenderQuad(&quad, x0, y0, 0, (x1 - x0) / width, (y1 - y0) / height);
    }

    //Art on the front and around the right side, and a lid in its colour
    void around(const Frame& frame, JTexture * texture, float x, float y, float width, float height, int edge, int alpha)
    {
        //the empty panel (it has no edge colour) is whole on the front, and its left part goes on the side
        const bool panel = edge < 0;
        const float front = panel ? width : width * 66 / 93, side = panel ? width * 0.2f : width - front, sideX = panel ? x : x + front, near = 0, far = 26.6f; //a little inside the soft edge of the box
        const PIXEL_TYPE light = ARGB(alpha, 255, 255, 255);
        float c[8];
        //the lid
        frame.at(0.2f, 0, far, c[0], c[1]);
        frame.at(66, 0, far, c[2], c[3]);
        frame.at(66, 0, near, c[4], c[5]);
        frame.at(0.2f, 0, near, c[6], c[7]);
        slanted(texture, x, y, front, std::max(1.f, height / 24), c, light);
        float px[4], py[4];
        for (int i = 0; i < 4; ++i)
        {
            px[i] = c[i * 2];
            py[i] = c[i * 2 + 1];
        }
        if (!panel)
            JRenderer::GetInstance()->FillPolygon(px, py, 4, SCREEN_COLOR(alpha * 65 / 100, edge >> 16, (edge >> 8) & 255, edge & 255));
        //the side, in strips: it gets smaller towards the back
        const int strips = 4;
        for (int i = 0; i < strips; ++i)
        {
            const float from = near + (far - near) * i / strips, to = near + (far - near) * (i + 1) / strips;
            frame.at(66, 0, from, c[0], c[1]);
            frame.at(66, 0, to, c[2], c[3]);
            frame.at(66, 88, to, c[4], c[5]);
            frame.at(66, 88, from, c[6], c[7]);
            slanted(texture, sideX + side * i / strips, y, side / strips, height, c, light);
        }
        upright(frame, texture, x, y, front, height, 0, 0, 66, 88, near, light);
    }

    //What is seen of the card on each box, and how large on a picture of 100x128
    const CoverArt::Crop kCrops[] = { CoverArt::WINDOW, CoverArt::WINDOW, CoverArt::CARD, CoverArt::AROUND };
    const float kSizes[][2] = { { 1, 1 }, { 53, 55 }, { 55.2f, 62.9f }, { 93, 88 } };

    string pictureOf(const DeckLook& look, float height)
    {
        return string(kStart) + (height > 100 ? "big_" : "") + kBoxFiles[look.box] + (DeckBoxes::hasColour(look.box) ? string("_") + kColourFiles[look.colour] : "") + ".png";
    }

    void picture(int box, const Frame& frame, JTexture * texture, float x, float y, float width, float height, int edge, int alpha)
    {
        const PIXEL_TYPE light = ARGB(alpha, 255, 255, 255);
        if (box == DeckBoxes::PAINTED)
            upright(frame, texture, x, y, width, height, 6.5f, 26.5f, 59.5f, 81.5f, 1.3f, light);
        else if (box == DeckBoxes::OPEN)
            upright(frame, texture, x, y, width, height, 5.4f, -11.8f, 60.6f, 51.1f, 3, light);
        else
            around(frame, texture, x, y, width, height, edge, alpha);
    }
}

const char * DeckBoxes::boxName(int box)
{
    return kBoxNames[box];
}

const char * DeckBoxes::colourName(int colour)
{
    return kColourNames[colour];
}

void DeckBoxes::load()
{
    gChosen.clear();
    gKnown.clear();
    string contents;
    if (!JFileSystem::GetInstance()->readIntoString(options.profileFile(kFile), contents))
        return;
    std::stringstream lines(contents);
    string line;
    while (std::getline(lines, line))
    {
        std::stringstream words(line);
        int deckId = 0;
        string word;
        if (words >> deckId >> word)
            gChosen[deckId] = word;
    }
}

DeckLook DeckBoxes::chosen(int deckId)
{
    DeckLook look;
    map<int, string>::const_iterator it = gChosen.find(deckId);
    if (it == gChosen.end())
        return look;
    string word = it->second;
    const size_t bar = word.find('|');
    if (bar != string::npos)
    {
        look.card = atoi(word.c_str() + bar + 1);
        word = word.substr(0, bar);
    }
    const size_t start = strlen(kStart), dot = word.rfind('.');
    if (word.compare(0, start, kStart) || dot == string::npos || dot < start)
        return look;
    word = word.substr(start, dot - start);
    const size_t line = word.find('_');
    look.box = placeOf(word.substr(0, line), kBoxFiles, BOXES);
    if (line != string::npos)
        look.colour = placeOf(word.substr(line + 1), kColourFiles, COLOURS);
    return look;
}

void DeckBoxes::choose(int deckId, const DeckLook& look)
{
    if (deckId < 1)
        return;
    if (look == DeckLook())
        gChosen.erase(deckId);
    else
    {
        ostringstream word;
        word << kStart << kBoxFiles[std::max(0, look.box)];
        if (look.colour >= 0)
            word << "_" << kColourFiles[look.colour];
        word << ".png";
        if (look.card)
            word << "|" << look.card;
        gChosen[deckId] = word.str();
    }
    write();
}

void DeckBoxes::forget(int deckId, bool deleted)
{
    load();
    map<int, string> left;
    bool changed = false;
    for (map<int, string>::const_iterator it = gChosen.begin(); it != gChosen.end(); ++it)
    {
        const bool moves = deleted && it->first > deckId;
        changed = changed || moves || it->first == deckId;
        if (it->first != deckId)
            left[moves ? it->first - 1 : it->first] = it->second;
    }
    if (!changed)
        return;
    gChosen = left;
    write();
}

std::vector<int> DeckBoxes::cardsOf(const string& deckFile)
{
    vector<int> cards;
    string contents;
    if (!JFileSystem::GetInstance()->readIntoString(deckFile, contents))
        return cards;
    std::stringstream lines(contents);
    string line;
    while (std::getline(lines, line))
    {
        if (line.size() && line[line.size() - 1] == '\r')
            line.erase(line.size() - 1);
        if (line.empty() || line[0] == '#')
            continue;
        if (line.find_first_not_of("0123456789-") == string::npos)
        {
            cards.push_back(atoi(line.c_str()));
            continue;
        }
        //a deck written with the names of its cards: that takes longer to read
        cards.clear();
        MTGDeck deck(deckFile, MTGCollection());
        for (map<int, int>::const_iterator it = deck.cards.begin(); it != deck.cards.end(); ++it)
            if (it->second > 0)
                cards.push_back(it->first);
        break;
    }
    return cards;
}

//Which colours of mana the cards cost
string DeckBoxes::coloursOf(const vector<int>& cards)
{
    bool has[Constants::MTG_COLOR_LAND] = { false };
    for (size_t c = 0; c < cards.size(); ++c)
    {
        MTGCard * card = c && cards[c] == cards[c - 1] ? NULL : MTGCollection()->getCardById(cards[c]);
        ManaCost * cost = card && card->data ? card->data->getManaCost() : NULL;
        for (int i = Constants::MTG_COLOR_ARTIFACT; cost && i < Constants::MTG_COLOR_LAND; ++i)
            if (cost->hasColor(i))
                has[i] = true;
    }
    string result;
    for (int i = Constants::MTG_COLOR_ARTIFACT; i < Constants::MTG_COLOR_LAND; ++i)
        result += has[i] ? '1' : '0';
    return result;
}

int DeckBoxes::colourFor(const vector<int>& cards)
{
    static const int kColours[] = { STEEL, 4, 1, 3, 2, 0 }; //green, blue, red, black, white
    const string colours = coloursOf(cards);
    int found = STEEL;
    for (int i = Constants::MTG_COLOR_GREEN; i <= Constants::MTG_COLOR_WHITE; ++i)
        if (colours[i] == '1')
            found = found == STEEL ? kColours[i] : (int) GOLD;
    return found;
}

vector<int> DeckBoxes::pictures(const vector<int>& cards)
{
    std::set<int> seen;
    vector<int> result;
    for (size_t i = 0; i < cards.size(); ++i)
    {
        MTGCard * card = seen.insert(cards[i]).second ? MTGCollection()->getCardById(cards[i]) : NULL;
        if (card && card->data)
            result.push_back(cards[i]);
    }
    std::sort(result.begin(), result.end(), better);
    return result;
}

DeckLook DeckBoxes::lookOf(DeckMetaData * deck)
{
    //the ready-made decks have numbers too, but nobody chose anything for them
    const string file = deck->getFilename();
    DeckLook look = file.find("premade") == string::npos ? chosen(deck->getDeckId()) : DeckLook();
    map<string, Known>::const_iterator it = gKnown.find(file);
    if (it == gKnown.end())
    {
        const vector<int> cards = cardsOf(file);
        const vector<int> all = pictures(cards);
        Known known;
        known.colour = colourFor(cards);
        known.card = all.empty() ? 0 : all[0];
        deck->setColorIndex(coloursOf(cards)); //the statistics of the player's own decks leave them empty
        it = gKnown.insert(std::make_pair(file, known)).first;
    }
    if (look.box < 0) look.box = LEATHER;
    if (look.colour < 0) look.colour = it->second.colour;
    if (!look.card) look.card = it->second.card;
    return look;
}

void DeckBoxes::render(const DeckLook& look, float x, float y, float height, CoverArt& art, bool ask, bool small)
{
    JRenderer * r = JRenderer::GetInstance();
    WResourceManager * pictures = WResourceManager::Instance();
    JQuadPtr box = pictures->RetrieveTempQuad(pictureOf(look, height));
    Frame frame;
    frame.x = x;
    frame.y = y;
    frame.scale = height / 128;
    if (hasPicture(look.box))
    {
        MTGCard * card = look.card ? MTGCollection()->getCardById(look.card) : NULL;
        CoverArt::Art shown;
        const bool there = art.find(card, kCrops[look.box], kSizes[look.box][0] * frame.scale, kSizes[look.box][1] * frame.scale, shown, ask, small);
        if (!there || shown.alpha < 255)
        {
            //no picture, or it is still on its way: a star on dark leather
            JQuadPtr blank = pictures->RetrieveTempQuad("deckbox_blank.png");
            if (blank.get())
                picture(look.box, frame, blank->mTex, 0.5f, 0.5f, blank->mWidth - 1, blank->mHeight - 1, -1, 255);
        }
        if (there)
            picture(look.box, frame, shown.texture, shown.x, shown.y, shown.width, shown.height, shown.edge, shown.alpha);
    }
    if (box.get())
    {
        box->SetHFlip(false);
        r->RenderQuad(box.get(), x, y, 0, height * 100 / 128 / box->mWidth, height / box->mHeight);
    }
}

bool DeckBoxes::fetch(const DeckLook& look, float height, CoverArt& art)
{
    WResourceManager::Instance()->RetrieveTempQuad(pictureOf(look, height));
    const float scale = height / 128;
    return !hasPicture(look.box) || !look.card
        || art.fetch(MTGCollection()->getCardById(look.card), kCrops[look.box], kSizes[look.box][0] * scale, kSizes[look.box][1] * scale);
}
