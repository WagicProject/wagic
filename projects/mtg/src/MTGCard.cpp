//------------------------------------------------------
//MTGCard Class
//-------------------------------------------------
//TODO Fill BasicAbilities

#include "PrecompiledHeader.h"

#include "MTGDeck.h"
#include "MTGCard.h"
#include "CardPrimitive.h"
#include "Subtypes.h"
#include "Translate.h"

using std::string;

SUPPORT_OBJECT_ANALYTICS(MTGCard)

MTGCard::MTGCard()
{
    init();
}

MTGCard::MTGCard(int set_id)
{
    init();
    setId = set_id;
}

MTGCard::MTGCard(MTGCard * source)
{
    rarity = source->rarity;
    mtgid = source->mtgid;
    setId = source->setId;
    data = source->data;
}

MTGCard::~MTGCard()
{
}

int MTGCard::init()
{
    setId = 0;
    mtgid = 0;
    data = NULL;
    rarity = Constants::RARITY_C;
    return 1;
}

void MTGCard::setMTGId(int id)
{
    mtgid = id;
}

int MTGCard::getMTGId() const
{
    return mtgid;
}
int MTGCard::getId() const
{
    return mtgid;
}
char MTGCard::getRarity() const
{
    return rarity;
}

void MTGCard::setRarity(char _rarity)
{
    rarity = _rarity;
}

const string MTGCard::getImageName()
{
    char out[24]; //asked for every card in every frame: a stringstream took 40 us on the PSP
    if (mtgid < 0)
    {
        //tokens that have negative id have an image name that is the absolute value of their id + letter "t"
        sprintf(out, "%dt.jpg", -mtgid);
    }
    else
    {
        sprintf(out, "%d.jpg", mtgid);
    }
    return out;
}

void MTGCard::setPrimitive(CardPrimitive * cp)
{
    data = cp;
}
