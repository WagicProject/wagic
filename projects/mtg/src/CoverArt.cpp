#include "PrecompiledHeader.h"

#include "CoverArt.h"
#include "MTGCard.h"
#include "MTGDeck.h"

#ifdef PSP
#include <pspgu.h>
#include <pspkernel.h>
#endif

namespace
{
    const float kGiveUp = 1.0f; //a picture that did not come after this long is not waited for
    const size_t kMost = 16;    //copies kept: 8 or 32 KB each

    //Where things are on the picture of a card, in parts of its width and height: right for the old frames and the new ones
    struct Area
    {
        float left, top, right, bottom;
        float at; //what is too wide is cut off on both sides: 0 all of it on the right, 1 all of it on the left
    };
    const Area kAreas[] = {
        { 0.10f, 0.128f, 0.90f, 0.542f, 0.5f },
        { 0.10f, 0.128f, 0.90f, 0.542f, 0.4f },
        { 0.045f, 0.035f, 0.955f, 0.779f, 0.5f },
    };

    //As much of the area as has the shape of what it is shown on
    void place(const JTexture * from, const Area& area, float shape, float& left, float& top, float& width, float& height)
    {
        const float wide = from->mWidth * (area.right - area.left), high = from->mHeight * (area.bottom - area.top);
        height = high;
        width = height * shape;
        if (width > wide)
        {
            width = wide;
            height = width / shape;
        }
        left = from->mWidth * area.left + (wide - width) * area.at;
        top = from->mHeight * area.top + (high - height) / 2;
    }

    bool isPlaceholder(JQuad * quad)
    {
        if (!quad)
            return true;
        //what the PSP gives while a picture loads: the back of a card
        const JQuadPtr back = WResourceManager::Instance()->GetQuad(kGenericCardID), small = WResourceManager::Instance()->GetQuad(kGenericCardThumbnailID);
        return (back.get() && quad->mTex == back->mTex) || (small.get() && quad->mTex == small->mTex);
    }

#ifdef PSP
    //The place of a dot in a texture of 16 bits, which the PSP keeps in blocks of 16 bytes by 8 lines
    inline int blockPlace(int x, int y, int texWidth)
    {
        return (y & ~7) * texWidth + (x & ~7) * 8 + (y & 7) * 8 + (x & 7);
    }

    bool readable(const JTexture * from)
    {
        return from && from->mBits && from->mTextureFormat == GU_PSM_5551;
    }

    u16 average(const JTexture * from, int x0, int y0, int x1, int y1)
    {
        const u16 * source = (const u16 *) from->mBits;
        int red = 0, green = 0, blue = 0;
        for (int v = y0; v < y1; ++v)
            for (int u = x0; u < x1; ++u)
            {
                const int dot = source[blockPlace(u, v, from->mTexWidth)];
                red += dot & 31;
                green += (dot >> 5) & 31;
                blue += (dot >> 10) & 31;
            }
        const int all = (x1 - x0) * (y1 - y0), half = all / 2;
        return (u16) (0x8000 | ((blue + half) / all) << 10 | ((green + half) / all) << 5 | ((red + half) / all));
    }

    //The middle of the art, a little larger than it is shown: each dot is the average of those it stands for, or fine lines would
    //sparkle. The whole picture takes 256 KB, this 8 or 32
    JTexture * cutArt(JTexture * from, const Area& area, float shownWidth, float shownHeight)
    {
        if (!readable(from)) return NULL;
        float left, top, width, height;
        place(from, area, shownWidth / shownHeight, left, top, width, height);
        const float step = std::max(1.f, std::max(height / (shownHeight * 1.25f), std::max(width, height) / 128));
        const int columns = std::min(128, (int) (width / step)), rows = std::min(128, (int) (height / step));
        if (columns < 8 || rows < 8) return NULL;
        const int side = columns > 64 || rows > 64 ? 128 : 64;
        //half as high with 32 bits is the same room as this with 16
        JTexture * art = JRenderer::GetInstance()->CreateTexture(side, side / 2);
        if (!art) return NULL;
        art->mTextureFormat = GU_PSM_5551;
        art->mTexHeight = side;
        art->mWidth = columns;
        art->mHeight = rows;
        u16 * target = (u16 *) art->mBits;
        left += (width - columns * step) / 2;
        top += (height - rows * step) / 2;
        for (int y = 0; y < rows; ++y)
            for (int x = 0; x < columns; ++x)
            {
                const int x0 = (int) (left + x * step), x1 = std::max(x0 + 1, std::min(from->mWidth, (int) (left + (x + 1) * step + 0.5f)));
                const int y0 = (int) (top + y * step), y1 = std::max(y0 + 1, std::min(from->mHeight, (int) (top + (y + 1) * step + 0.5f)));
                target[blockPlace(x, y, side)] = average(from, x0, y0, x1, y1);
            }
        sceKernelDcacheWritebackAll();
        return art;
    }

    // ------------------------------------------------------------------ copies on the memory card
    // Loading the picture of a card takes a third of a second, reading its small copy a hundredth
    const char * const kFolder = "boxart";
    const size_t kMostFiles = 100; //8 or 18 KB each
    const u32 kMagic = 0x31414257; //"WBA1"

    struct CopyHead
    {
        u32 magic, sum;
        int pack, edge; //pack: how large the zip was that the picture came from
        u16 side, columns, rows, unused;
    };

    string copyName(MTGCard * card, int crop, float width, float height)
    {
        ostringstream name;
        name << kFolder << "/" << card->getMTGId() << "_" << crop << "_" << (int) (width + 0.5f) << "x" << (int) (height + 0.5f)
             << "_" << options[Options::ACTIVE_THEME].str << ".art";
        return name.str();
    }

    int packSize(MTGCard * card)
    {
        const string set = setlist[card->setId];
        izfstream file;
        if (!JFileSystem::GetInstance()->openForRead(file, "sets/" + set + "/" + set + ".zip"))
            return 0;
        const int size = JFileSystem::GetInstance()->GetFileSize(file);
        file.close();
        return size;
    }

    size_t bytesOf(int side, int rows)
    {
        return side * 2 * ((rows + 7) & ~7);
    }

    u32 sumOf(const char * dots, size_t bytes)
    {
        u32 sum = 5381;
        for (size_t i = 0; i < bytes; ++i)
            sum = sum * 33 + (unsigned char) dots[i];
        return sum;
    }

    //NULL: there is none, or it is damaged
    JTexture * readCopy(const string& name, MTGCard * card, bool check, int& edge)
    {
        string contents;
        CopyHead head;
        if (!JFileSystem::GetInstance()->readIntoString(name, contents) || contents.size() < sizeof(head))
            return NULL;
        memcpy(&head, contents.data(), sizeof(head));
        if (head.magic != kMagic || (head.side != 64 && head.side != 128) || head.columns < 8 || head.columns > head.side || head.rows < 8 || head.rows > head.side)
            return NULL;
        const size_t bytes = bytesOf(head.side, head.rows);
        const char * dots = contents.data() + sizeof(head);
        if (contents.size() != sizeof(head) + bytes || sumOf(dots, bytes) != head.sum || (check && packSize(card) != head.pack))
            return NULL;
        JTexture * art = JRenderer::GetInstance()->CreateTexture(head.side, head.side / 2);
        if (!art) return NULL;
        art->mTextureFormat = GU_PSM_5551;
        art->mTexHeight = head.side;
        art->mWidth = head.columns;
        art->mHeight = head.rows;
        memcpy(art->mBits, dots, bytes);
        sceKernelDcacheWritebackAll();
        edge = head.edge;
        return art;
    }

    void writeCopy(const string& name, MTGCard * card, const JTexture * art, int edge)
    {
        JFileSystem * files = JFileSystem::GetInstance();
        const size_t bytes = bytesOf(art->mTexWidth, art->mHeight);
        CopyHead head;
        head.magic = kMagic;
        head.sum = sumOf((const char *) art->mBits, bytes);
        head.pack = packSize(card);
        head.edge = edge;
        head.side = (u16) art->mTexWidth;
        head.columns = (u16) art->mWidth;
        head.rows = (u16) art->mHeight;
        head.unused = 0;
        //those of cards that are on no box any more would stay for ever: now and then all of them go
        const vector<string> old = files->scanfolder(kFolder);
        if (old.empty())
            files->MakeDir(kFolder);
        for (size_t i = 0; old.size() >= kMostFiles && i < old.size(); ++i)
            files->Remove(string(kFolder) + "/" + old[i]);
        std::ofstream file;
        if (!files->openForWrite(file, name, std::ios_base::out | std::ios_base::binary))
            return;
        file.write((const char *) &head, sizeof(head));
        file.write((const char *) art->mBits, bytes);
        file.close();
    }
#endif

    int edgeOf(const JTexture * from, float x, float y, float width, float height)
    {
#ifdef PSP
        if (readable(from))
        {
            const int left = (int) x, top = (int) y;
            const int dot = average(from, left, top, std::max(left + 1, (int) (x + width)), std::max(top + 1, (int) (y + height / 24)));
            return ((dot & 31) * 255 / 31) << 16 | (((dot >> 5) & 31) * 255 / 31) << 8 | ((dot >> 10) & 31) * 255 / 31;
        }
#else
        (void) from; (void) x; (void) y; (void) width; (void) height;
#endif
        return 0x60584E;
    }
}

CoverArt::CoverArt(bool several, Copies copies) :
    mSeveral(several), mCopies(copies), mFor(-1), mAt(-10), mTime(0)
{
}

CoverArt::~CoverArt()
{
    forget();
}

void CoverArt::wait(float seconds)
{
    mFor = 0;
    mAt = mTime - kGiveUp + seconds;
}

void CoverArt::forget()
{
    for (Pieces::iterator it = mPieces.begin(); it != mPieces.end(); ++it)
        SAFE_DELETE(it->second.art);
    mPieces.clear();
    mFor = -1;
}

//The one that was not shown for the longest time goes; never one that may still be on the screen
void CoverArt::makeRoom()
{
    while (mPieces.size() >= kMost)
    {
        Pieces::iterator oldest = mPieces.begin();
        for (Pieces::iterator it = mPieces.begin(); it != mPieces.end(); ++it)
            if (it->second.used < oldest->second.used)
                oldest = it;
        if (oldest->second.used > mTime - 0.5f)
            return;
        SAFE_DELETE(oldest->second.art);
        mPieces.erase(oldest);
    }
}

bool CoverArt::fetch(MTGCard * card, Crop crop, float width, float height)
{
    Art art;
    return !card || options[Options::DISABLECARDS].number || find(card, crop, width, height, art)
        || WResourceManager::Instance()->RetrieveError() == CACHE_ERROR_404 || mPieces[std::make_pair(card->getMTGId(), (int) crop)].asked > 3;
}

bool CoverArt::find(MTGCard * card, Crop crop, float width, float height, Art& art, bool ask, bool small)
{
    if (!card) return false;
    const std::pair<int, int> key(card->getMTGId(), crop);
    if (!mPieces.count(key))
        makeRoom();
    Piece& piece = mPieces[key];
    piece.used = mTime;
    WResourceManager * pictures = WResourceManager::Instance();
    JQuadPtr whole;
#ifdef PSP
    if (!piece.art && mCopies != NONE && !piece.looked && !options[Options::DISABLECARDS].number)
    {
        piece.looked = true;
        piece.art = readCopy(copyName(card, crop, width, height), card, mCopies == CHECKED, piece.edge);
        if (piece.art)
            piece.since = mTime - 1; //nothing to wait for: it does not come in slowly
    }
    if (!piece.art)
#endif
    {
        whole = pictures->RetrieveCard(card, RETRIEVE_EXISTING);
        if (isPlaceholder(whole.get()) && ask)
        {
            //one after the other where there are several, and not for ever
            const bool busy = mFor >= 0 && mTime - mAt <= kGiveUp && (mSeveral || mFor == card->getMTGId());
            if (piece.asked < 3 && !busy)
            {
                whole = pictures->RetrieveCard(card);
                mFor = card->getMTGId();
                mAt = mTime;
                ++piece.asked;
            }
        }
        bool ready = !isPlaceholder(whole.get());
        if (ready)
        {
            if (mFor == card->getMTGId()) mFor = -1;
            if (piece.edge < 0)
            {
                float x, y, w, h;
                place(whole->mTex, kAreas[crop], width / height, x, y, w, h);
                piece.edge = edgeOf(whole->mTex, x, y, w, h);
            }
#ifdef PSP
            if (piece.asked <= 3)
                piece.art = cutArt(whole->mTex, kAreas[crop], width, height);
            if (!piece.art)
            {
                piece.asked = 4; //it can't be made: not tried again
                ready = false;
            }
            else if (mCopies != NONE)
                writeCopy(copyName(card, crop, width, height), card, piece.art, piece.edge);
#endif
        }
        if (ready && piece.since <= 0)
            piece.since = mTime;
        if (!ready)
        {
            if (!small)
                return false;
            whole = pictures->RetrieveCard(card, RETRIEVE_EXISTING, TEXTURE_SUB_THUMB);
            if (isPlaceholder(whole.get()))
                return false;
            art.keep = whole;
            art.texture = whole->mTex;
            place(whole->mTex, kAreas[crop], width / height, art.x, art.y, art.width, art.height);
            art.alpha = 255;
            art.edge = edgeOf(whole->mTex, art.x, art.y, art.width, art.height);
            piece.since = mTime - 1; //the large one takes its place at once
            return true;
        }
    }
    art.keep = whole;
#ifdef PSP
    art.texture = piece.art;
    art.x = art.y = 0.5f;
    art.width = piece.art->mWidth - 1.f;
    art.height = piece.art->mHeight - 1.f;
#else
    art.texture = whole->mTex;
    place(whole->mTex, kAreas[crop], width / height, art.x, art.y, art.width, art.height);
#endif
    art.alpha = (int) (255 * std::max(0.f, std::min(1.f, (mTime - piece.since) / 0.25f)));
    art.edge = piece.edge;
    return true;
}
