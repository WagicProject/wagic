#ifndef WAGIC_CARD_TRADE_H
#define WAGIC_CARD_TRADE_H

#include "Binders.h"
#include "CardGui.h"
#include "FriendLink.h"
#include "GameOptions.h"
#include "MTGDeck.h"
#include "PanelLook.h"
#include "Learning.h"
#include "MenuSound.h"
#include "SavedFiles.h"

// One pair of offers at a time, over FriendLink's ordered, reliable channel.
// Only signed printing IDs cross the link (negative means include the foil).
class CardTrade
{
    typedef vector<int> List;
    enum { PAGE = 6, LIMIT = 120 };
    FriendLink& link;
    bool series, capable, joined, invitedByPeer, browsing, reviewing, ready, otherReady, done, saved;
    unsigned int account, peer, offerId;
    unsigned int offered, seen; //the number of the last offer: this player's, the friend's
    string result;
    int received, inspect;
    bool textOnly;
#ifdef PSP
    bool foilTip;
#endif
    int give, take, wanted, asked, tab, mineAt, otherAt;
    List all, mine, theirs, shown;
    BinderData books;
    string title, status, ticket, pending, snapshot;
    JFileSystem * fs;

    static string file(const string& name) { return options.profileFile(name, "", false); }
    static string num(int n) { ostringstream s; s << n; return s.str(); }
    void send(const string& s) { link.send("swap " + s); }
    static MTGCard * card(int n)
    {
        if (n == 0 || n < -2147483647) return NULL;
        MTGCard * c = MTGCollection()->getCardById(abs(n));
        return c && c->data && c->getRarity() != Constants::RARITY_T ? c : NULL;
    }
    static string label(int n)
    {
        MTGCard * c = card(n);
        return c ? (n < 0 ? "* " : "") + c->data->getName() + "  " + setlist[c->setId] : "-";
    }
    // trade.pending: what this player agreed to and the friend may have saved
    // already. A line for each friend: who, the ticket, the card given, the one received.
    struct Open
    {
        unsigned int partner;
        string ticket;
        int give, take;
        Open() : partner(0), give(0), take(0) {}
        bool read(const string& line)
        {
            istringstream in(line);
            return (in >> partner >> ticket >> give >> take) && partner && give && take;
        }
    };
    static vector<string> openTrades()
    {
        vector<string> lines;
        string raw, line;
        if (!JFileSystem::GetInstance()->readIntoString(file("trade.pending"), raw)) return lines;
        istringstream in(raw);
        // Half a line is from before anything was agreed on: it says nothing.
        while (getline(in, line))
            if (Open().read(line)) lines.push_back(line);
        return lines;
    }
    // Replaces the line of this friend. Empty: there is none any more.
    bool keepOpen(const string& line)
    {
        const vector<string> lines = openTrades();
        string text = line.empty() ? "" : line + "\n";
        for (size_t i = 0; i < lines.size(); ++i)
        {
            Open other;
            if (other.read(lines[i]) && other.partner != peer) text += lines[i] + "\n";
        }
        if (text.size()) return SavedFiles::write(file("trade.pending"), text);
        return !fs->FileExists(file("trade.pending")) || fs->Remove(file("trade.pending"));
    }
    static bool has(const List& v, int n) { return find(v.begin(), v.end(), n) != v.end(); }
    static bool order(int a, int b)
    {
        if ((a < 0) != (b < 0)) return a < 0;
        MTGCard * x = card(a), * y = card(b);
        if (x->setId != y->setId) return x->setId < y->setId;
        return x->data->getName() < y->data->getName();
    }

    // The same copy can be used by several decks. Reserve the largest use in any one.
    void inventory()
    {
        MTGDeck pool(file(PLAYER_COLLECTION), MTGCollection());
        map<int,int> keep;
        string root = file("");
        if (root.size() && root[root.size()-1] != '/') root += "/";
        vector<string> paths = fs->scanfolder(root);
        for (size_t i = 0; i < paths.size(); ++i)
        {
            string path = paths[i];
            for (size_t j = 0; j < path.size(); ++j) path[j] = (char)tolower((unsigned char)path[j]);
            if (path.compare(0,4,"deck") || path.size() < 9 || path.find_first_not_of("0123456789",4) != path.size()-4
                || path.substr(path.size()-4) != ".txt") continue;
            string filename = root + path;
            if (!fs->FileExists(filename)) filename = root + paths[i];
            MTGDeck deck(filename, MTGCollection());
            string raw;
            if (!deck.totalCards() && deck.Sideboard.empty() && deck.CommandZone.empty() && !fs->readIntoString(filename, raw))
            {
                all.clear();
                refuse(_("Could not check a saved deck."));
                return;
            }
            for (size_t j = 0; j < deck.Sideboard.size(); ++j) deck.cards[atoi(deck.Sideboard[j].c_str())]++;
            for (size_t j = 0; j < deck.CommandZone.size(); ++j) deck.cards[atoi(deck.CommandZone[j].c_str())]++;
            for (size_t j = 0; j < deck.DungeonZone.size(); ++j) deck.cards[atoi(deck.DungeonZone[j].c_str())]++;
            for (map<int,int>::iterator it = deck.cards.begin(); it != deck.cards.end(); ++it)
                keep[it->first] = max(keep[it->first], it->second);
        }
        const vector<string> lines = openTrades();
        for (size_t i = 0; i < lines.size(); ++i)
        {
            Open other;
            if (other.read(lines[i]) && other.partner != peer) keep[abs(other.give)]++;
        }
        all.clear();
        for (map<int,int>::iterator it = pool.cards.begin(); it != pool.cards.end(); ++it)
        {
            int n = it->first;
            if (n > 0 && it->second > keep[n] && card(n))
                all.push_back(pool.foilPrintings.count(n) ? -n : n);
        }
        sort(all.begin(), all.end(), order);
        books.load();
        selectTab(0);
    }

    void selectTab(int index)
    {
        tab = index;
        mine.clear();
        mineAt = 0;
        title = tab ? books.binders[tab-1].name : _("My spare cards");
        for (size_t i = 0; i < all.size(); ++i)
            if (!tab || books.binders[tab-1].has(abs(all[i]))) mine.push_back(all[i]);
    }

    bool writeChecked(const string& path, const string& data)
    {
        ofstream out;
        if (!fs->openForWrite(out, file(path))) return false;
        out << data;
        out.close();
        string check;
        return out.good() && fs->readIntoString(file(path), check) && check == data;
    }

    bool receipt(const string& id)
    {
        string raw;
        return fs->readIntoString(file(PLAYER_COLLECTION), raw) && raw.find("\n#SWAP:" + id + "\n") != string::npos;
    }

    // Preserve unknown metadata. Only exchange an exact, numbered printing.
    // Agreed: the friend has saved this trade. It is carried out even if a deck
    // needs the card by now, or if it is not there any more.
    bool stage(bool agreed = false)
    {
        if ((!agreed && !has(all, give)) || !card(take) || abs(give) == abs(take)) return false;
        if (!fs->readIntoString(file(PLAYER_COLLECTION), snapshot)) return false;
        istringstream in(snapshot);
        string row, next;
        bool removed = false, foil = false;
        while (getline(in,row))
        {
            if (row.size() && row[row.size()-1] == '\r') row.resize(row.size()-1);
            if (!removed && row == num(abs(give))) { removed = true; continue; }
            if (row == "#FOIL:" + num(abs(take))) foil = true;
            next += row + "\n";
        }
        if (!removed && !agreed) return false;
        next += num(abs(take)) + "\n";
        if (take < 0 && !foil) next += "#FOIL:" + num(abs(take)) + "\n";
        next += "#SWAP:" + ticket + "\n";
        return writeChecked("trade.next", next) && writeChecked("trade.backup", snapshot);
    }

    bool commit()
    {
        if (receipt(ticket)) return true;
        string current;
        if (!fs->readIntoString(file(PLAYER_COLLECTION), current) || current != snapshot) return false;
        // SavedFiles::finishAll must not take an older one for the new collection.
        if (fs->FileExists(file(PLAYER_COLLECTION) + ".tmp")) fs->Remove(file(PLAYER_COLLECTION) + ".tmp");
        if (!fs->Rename(file("trade.next"), file(PLAYER_COLLECTION)))
        {
            fs->Rename(file("trade.backup"), file(PLAYER_COLLECTION));
            return false;
        }
        BinderData::noteNewCards(List(1,abs(take)));
        return true;
    }

    void stop(const string& why)
    {
        status = why;
        done = true;
        reviewing = false;
    }

    // The friend must know: they would wait for this side.
    void refuse(const string& why)
    {
        send("abort");
        stop(why);
    }

    void complete()
    {
        received = take;
        stop(_("Trade complete"));
    }

    void clearPending()
    {
        keepOpen("");
        pending.clear();
    }

    void begin()
    {
        inventory();
        if (done) return;
        const vector<string> lines = openTrades();
        for (size_t i = 0; i < lines.size(); ++i)
        {
            Open last;
            if (!last.read(lines[i]) || last.partner != peer) continue;
            pending = lines[i];
            ticket = last.ticket;
            give = last.give;
            take = last.take;
            if (!card(give) || !card(take)) { refuse(_("Cannot read pending trade")); return; }
            ready = true;
            send("check " + ticket);
            return;
        }
        status = _("Offer one card or share this page. The rest stays private.");
    }

    // Both players confirm the same pair. The host records the decision with the
    // cards. A returning guest queries that receipt before touching its collection.
    string pairId() const
    {
        ostringstream s;
        s << link.session();
        if (series) s << '.' << offerId;
        s << '.' << (link.isHost() ? account : peer) << '.' << (link.isHost() ? peer : account)
          << '.' << (link.isHost() ? give : take) << '.' << (link.isHost() ? take : give)
          // Also which offers: who takes a card back and offers it again must not meet an older "ready".
          << '.' << (link.isHost() ? offered : seen) << '.' << (link.isHost() ? seen : offered);
        return s.str();
    }

    void sendOffer()
    {
        ostringstream s;
        s << "offer " << give << ' ' << ++offered;
        send(s.str());
    }

    void decide()
    {
        if (!link.isHost() || !ready || !otherReady || saved) return;
        if (!commit()) { send("abort"); stop(_("Could not save. Trade cancelled.")); return; }
        saved = true;
        send("saved " + ticket);
    }

    void confirm()
    {
        ticket = pairId();
        if (receipt(ticket)) { send("abort"); stop(_("Repeated trade. Reconnect to start again.")); return; }
        if (!stage()) { send("abort"); stop(_("Could not prepare trade. Check free space.")); return; }
        if (!link.isHost())
        {
            ostringstream s;
            s << peer << ' ' << ticket << ' ' << give << ' ' << take;
            pending = s.str();
            if (!keepOpen(pending))
            {
                clearPending();
                send("abort");
                stop(_("Cannot save pending trade."));
                return;
            }
        }
        ready = true;
        send("ready " + ticket);
        decide();
    }

public:
    explicit CardTrade(FriendLink& connection, const string& previous = "", int receivedCard = 0) :
        link(connection), series(!previous.empty()), capable(series), joined(false), invitedByPeer(false),
        browsing(false), reviewing(false), ready(false), otherReady(false), done(false), saved(false), account(0), peer(0), offerId(0), offered(0), seen(0), result(previous),
        received(receivedCard), inspect(0), textOnly(false),
        give(0), take(0), wanted(0), asked(0), tab(0), mineAt(0), otherAt(0), fs(JFileSystem::GetInstance())
    {
#ifdef PSP
        foilTip = received < 0 && Learning::first(Learning::FOIL);
#endif
        if (series) return;
        send("v2");
        send("v1");
    }
    bool supportsSeries() const { return series; }
    bool active() const { return joined || !result.empty(); }
    bool trading() const { return joined; }
    bool withdrawForDuel()
    {
        if (!series || !joined || invitedByPeer || done) return false;
        joined = false;
        return true;
    }
    void decline() { send("abort"); invitedByPeer = false; }
    bool finished() const { return done && series && (pending.empty() || snapshot.empty()); }
    // So many copies of a card are promised to friends who may have saved the trade already.
    static int promised(int id)
    {
        const vector<string> lines = openTrades();
        int count = 0;
        for (size_t i = 0; i < lines.size(); ++i)
        {
            Open open;
            if (open.read(lines[i]) && abs(open.give) == id) ++count;
        }
        return count;
    }
    CardTrade * nextTrade()
    {
        return NEW CardTrade(link, status, received);
    }
    bool invited() const { return invitedByPeer; }
    bool available() const { return capable; }

    void receive(const string& msg)
    {
        if (msg.size() > 180 || done) return;
        if (msg == "abort" && !joined) { invitedByPeer = false; return; }
        if (msg == "v2") { series = true; return; }
        if (msg == "v1") { capable = true; return; }
        istringstream in(msg);
        string op;
        in >> op;
        if (op == "join" && !saved)
        {
            unsigned int n = 0, offer = 0;
            if (!(in >> n) || !n) return;
            if (series && !link.isHost() && !(in >> offer)) return;
            peer = n;
            offerId = link.isHost() ? offerId : offer;
            if (invitedByPeer)
            {
                // The first answer crossed a cancelled invitation: this one counts,
                // and what was asked or offered here since then was never seen there.
                if (!pending.empty() && snapshot.empty()) { send("check " + ticket); return; }
                if (!pending.empty()) clearPending();
                take = 0;
                theirs.clear();
                shown.clear();
                otherAt = 0;
                ready = otherReady = reviewing = false;
                inspect = 0;
                snapshot.clear();
                if (give) sendOffer();
                return;
            }
            invitedByPeer = true;
            if (joined) begin();
            return;
        }
        if (joined && !invitedByPeer && msg == "abort")
        {
            stop(_("Your friend declined the trade"));
            return;
        }
        if (!joined || !invitedByPeer) return;
        if (op == "check" && !ready && !saved)
        {
            string id, raw;
            if (!(in >> id) || id.size() > 100 || id.find_first_not_of("0123456789.-") != string::npos
                || !fs->readIntoString(file(PLAYER_COLLECTION), raw)) return;
            // A card that was offered here before the question arrived was never seen there.
            give = take = 0;
            reviewing = false;
            ticket = id;
            if (receipt(id)) { saved = true; ready = true; send("saved " + id); }
            else { send("none " + id); stop(_("Previous swap was cancelled.")); }
            return;
        }
        if (saved)
        {
            if (msg == "ack " + ticket) complete();
            else if (msg == "check " + ticket) send("saved " + ticket); // asked again: the first answer was not heard
            return;
        }
        if (!pending.empty() && msg == "saved " + ticket && ready)
        {
            if (!receipt(ticket) && ((snapshot.empty() && !stage(true)) || !commit()))
            {
                stop(_("Save failed. Reconnect to finish this trade."));
                return;
            }
            clearPending();
            send("ack " + ticket);
            complete();
            return;
        }
        if (!pending.empty() && snapshot.empty())
        {
            if (msg == "none " + ticket) { clearPending(); stop(_("Previous swap was cancelled.")); }
            else if (msg == "abort") stop(_("Trade cancelled"));
            return;
        }
        if (msg == "abort") { if (!pending.empty()) clearPending(); stop(_("Trade cancelled")); return; }
        if (msg == "ready " + pairId() && give && take && abs(give) != abs(take))
        {
            otherReady = true;
            decide();
            return;
        }
        if (otherReady) return;
        int n = 0;
        if (op == "offer" && (in >> n) && card(n))
        {
            seen = 0;
            in >> seen;
            if (!pending.empty()) clearPending();
            take = n;
            if (reviewing) inspect = 0;
            ready = reviewing = false;
            snapshot.clear();
            status = give ? _("Both offers are in. Review before confirming.") :
                _("Choose a card to offer in return.");
        }
        else if (op == "page")
        {
            for (int i = 0; i < PAGE && (in >> n); ++i)
                if (card(n) && !has(theirs,n) && theirs.size() < LIMIT) theirs.push_back(n);
            status = ButtonHints::text("New cards shared. Press {right} to browse.");
        }
        else if (op == "ask" && (in >> n) && has(shown,n))
        {
            asked = n;
            status = _("Wanted  ") + label(n);
            if (!ready && !reviewing)
            {
                selectTab(0);
                mineAt = (int)(find(mine.begin(),mine.end(),n) - mine.begin());
                browsing = false;
            }
        }
    }

    void press(JButton key)
    {
        if (key == JGE_BTN_SEC)
            MenuSound::play(MenuSound::BACK);
        else if (key == JGE_BTN_OK)
            MenuSound::play(MenuSound::CHOOSE);
        else if (key == JGE_BTN_PREV || key == JGE_BTN_NEXT)
            MenuSound::play(MenuSound::TAB);
        else if (key == JGE_BTN_UP || key == JGE_BTN_DOWN || key == JGE_BTN_LEFT || key == JGE_BTN_RIGHT)
            MenuSound::play(MenuSound::MOVE);
        if (!result.empty())
        {
            if (key == JGE_BTN_OK || key == JGE_BTN_SEC)
            {
                result.clear();
                received = 0;
            }
            return;
        }
        if (!joined)
        {
            if (!capable || key != JGE_BTN_PRI || link.isBroken()) return;
            string value;
            if (fs->readIntoString(file("trade.id"), value))
            {
                istringstream in(value);
                in >> account;
            }
            if (!account)
            {
                account = ((unsigned int)rand() ^ (unsigned int)JGEGetTime() ^ (unsigned int)time(NULL)) | 1;
                ostringstream s;
                s << account;
                if (!writeChecked("trade.id",s.str())) { joined = true; stop(_("Cannot save trade profile.")); return; }
            }
            joined = true;
            ostringstream s;
            s << "join " << account;
            if (series && link.isHost())
            {
                // A pair of friends can exchange the same printings again in this session.
                offerId = (unsigned int)JGEGetTime();
                s << ' ' << offerId;
            }
            send(s.str());
            if (invitedByPeer) begin();
            return;
        }
        if (done)
        {
            if (key == JGE_BTN_SEC && (!link.unsentBytes() || link.isBroken())) link.leave();
            return;
        }
        if (link.isBroken())
        {
            if (key == JGE_BTN_SEC) link.leave();
            return;
        }
        if (ready) return;
        if (inspect)
        {
            if (key == JGE_BTN_CANCEL) textOnly = !textOnly;
            if (key == JGE_BTN_SEC || key == JGE_BTN_OK) inspect = 0;
            return;
        }
        if (key == JGE_BTN_SEC)
        {
            if (reviewing) { reviewing = false; return; }
            send("abort");
            stop(_("Trade cancelled"));
            return;
        }
        if (!invitedByPeer) return;
        if (reviewing)
        {
            if (key == JGE_BTN_MENU) confirm();
            else if (key == JGE_BTN_CANCEL) { inspect = take; textOnly = false; }
            return;
        }
        if (key == JGE_BTN_PRI)
        {
            if (give && take && abs(give) != abs(take)) reviewing = true;
            else if (!give) status = ButtonHints::text("Choose a card and press {ok} to offer it.");
            else if (!take) status = PanelLook::with(_("Waiting for %s to offer a card"), link.friendName());
            else status = _("Offer two different cards.");
            return;
        }
        if (key == JGE_BTN_RIGHT || key == JGE_BTN_LEFT) browsing = !browsing;
        if (key == JGE_BTN_CTRL && !browsing) selectTab((tab+1) % (books.binders.size()+1));
        List& v = browsing ? theirs : mine;
        int& pos = browsing ? otherAt : mineAt;
        int count = (int)v.size();
        if (!count) return;
        if (key == JGE_BTN_UP) pos = (pos+count-1)%count;
        if (key == JGE_BTN_DOWN) pos = (pos+1)%count;
        if (key == JGE_BTN_NEXT) pos = pos/PAGE*PAGE + PAGE >= count ? 0 : pos/PAGE*PAGE + PAGE;
        if (key == JGE_BTN_PREV) pos = pos < PAGE ? (count-1)/PAGE*PAGE : pos/PAGE*PAGE-PAGE;
        if (key == JGE_BTN_OK)
        {
            if (browsing)
            {
                wanted = v[pos];
                send("ask " + num(wanted));
                status = _("Requested  ") + label(wanted);
            }
            else if (!otherReady || !give)
            {
                if (give != v[pos])
                {
                    give = v[pos];
                    sendOffer();
                }
                status = take ? _("Both offers are in. Review before confirming.") :
                    PanelLook::with(_("Waiting for %s to offer a card"), link.friendName());
            }
            else status = ButtonHints::text("Friend confirmed. {back} cancels the swap.");
        }
        if (key == JGE_BTN_CANCEL && browsing)
        {
            inspect = v[pos];
            textOnly = false;
        }
        if (key == JGE_BTN_CANCEL && !browsing)
        {
            ostringstream s;
            s << "page";
            int added = 0;
            for (int i = pos/PAGE*PAGE; i < count && i < pos/PAGE*PAGE+PAGE && shown.size() < LIMIT; ++i)
                if (!has(shown,v[i])) { shown.push_back(v[i]); s << ' ' << v[i]; ++added; }
            if (added) send(s.str());
            status = num((int)shown.size()) + _(" / 120 cards shared until you leave.");
        }
    }

    void render()
    {
        using namespace PanelLook;
        if (inspect && !done && !link.isBroken())
        {
            renderBackground(160);
            CardGui::DrawCard(card(inspect),Pos(132,135,1.0f,0,255),textOnly ? DrawMode::kText : DrawMode::kNormal,false,false,false,inspect<0);
            write(label(inspect),244,68,1.12f,gold(),JGETEXT_LEFT,218);
            write(inspect < 0 ? translateAs("Foil", "finish") : _("Regular"),244,95,1,white());
            SimpleMenu::RenderButtonHint(JGE_BTN_CANCEL, textOnly ? _("Show art") : _("Read rules"),244,162);
            SimpleMenu::RenderButtonHint(JGE_BTN_SEC, _("Back"),244,193);
            return;
        }
        renderFrame(_("Trade cards"),link.friendName());
        if (!result.empty())
        {
            if (received)
            {
                CardGui::DrawCard(card(received),Pos(134,141,0.64f,0,255),DrawMode::kNormal,false,false,false,received<0);
                write(result,208,79,1.2f,gold(),JGETEXT_LEFT,196);
                write(_("You received"),208,117,1,grey());
                write(label(received),208,138,1.05f,white(),JGETEXT_LEFT,196);
#ifdef PSP
                if (foilTip)
                    Learning::note(201,161,212,"Your first foil","Binders > Special cards","This printing shines in decks.");
                else
#endif
                    write(received < 0 ? _("Foil added to your collection") : _("Added to your collection"),208,177,0.95f,gold(),JGETEXT_LEFT,196);
            }
            else
            {
                write(result,240,110,1.2f,gold(),JGETEXT_CENTER,330);
                write(with(_("Still connected to %s"), link.friendName()),240,152,1,white(),JGETEXT_CENTER,330);
            }
            SimpleMenu::RenderButtonHint(JGE_BTN_OK, _("Back to decks and trades"), 60, kHintY);
            return;
        }
        if (done || link.isBroken() || !invitedByPeer || (ready && !reviewing))
        {
            string line = done ? status : link.isBroken() ? _("Connection lost") :
                !invitedByPeer ? with(_("Waiting for %s to join"), link.friendName()) : _("Checking the previous trade...");
            write(line,240,109,1.14f,gold(),JGETEXT_CENTER,338);
            if (!done) renderDots(240,150,JGEGetTime()/1000.0f);
            if (ready && (link.isBroken() || !pending.empty()))
                write(_("Reconnect on the same profiles to finish."),240,184,1,white(),JGETEXT_CENTER,330);
            if (ready && !done && !link.isBroken())
                write(_("Stay connected"),240,250,1,gold(),JGETEXT_CENTER);
            else
                SimpleMenu::RenderButtonHint(JGE_BTN_SEC, !done && !link.isBroken() ? _("Cancel invitation") : _("Leave"), 60, kHintY);
            return;
        }
        if (reviewing)
        {
            write(_("Give one"),150,53,1,gold(),JGETEXT_CENTER);
            write(_("Receive one"),330,53,1,gold(),JGETEXT_CENTER);
            for (int i = 0; i < 2; ++i)
            {
                int n = i ? take : give;
                float x = i ? 330 : 150;
                CardGui::DrawCard(card(n),Pos(x,124,0.36f,0,255),DrawMode::kNormal,false,false,false,n<0);
                write(label(n),x,180,1,white(),JGETEXT_CENTER,167);
                write((n<0 ? _("Foil #") : _("Regular #")) + num(abs(n)),x,196,0.9f,gold(),JGETEXT_CENTER,165);
            }
            write(otherReady && !ready ? with(_("%s has confirmed. Your decision."),link.friendName()) :
                give < 0 || take < 0 ? _("Both players keep the foil finish.") : _("One copy each. Both players must confirm."),
                240,218,0.93f,grey(),JGETEXT_CENTER,338);
            if (ready)
                write(otherReady ? _("Saving the trade together...") : with(_("Waiting for %s to confirm"), link.friendName()),
                    240,249,1,gold(),JGETEXT_CENTER,430);
            else
            {
                write(ButtonHints::text("{menu}   Confirm"),60,249,1,gold());
                SimpleMenu::RenderButtonHint(JGE_BTN_CANCEL, _("Inspect offer"),194,kHintY);
                SimpleMenu::RenderButtonHint(JGE_BTN_SEC, _("Back"),351,kHintY);
            }
            return;
        }
        const List& v = browsing ? theirs : mine;
        int pos = browsing ? otherAt : mineAt;
        string head = browsing ? with(_("%s shared"), link.friendName()) : title;
        write(head + "   " + num(v.empty()?0:pos+1) + "/" + num((int)v.size()),74,52,1.02f,gold(),JGETEXT_LEFT,202);
        write(browsing ? _("< My cards") : _("Their cards >"),408,52,0.88f,white(),JGETEXT_RIGHT);
        if (v.empty())
        {
            write(browsing ? _("No pages shared yet") : _("No spare copies here"),240,105,1.1f,gold(),JGETEXT_CENTER);
            write(browsing ? with(_("%s can share a page from their binder."), link.friendName()) :
                _("Cards needed by saved decks stay protected."),240,134,1,grey(),JGETEXT_CENTER,328);
        }
        else
        {
            int first = pos/PAGE*PAGE;
            for (int i = first; i < first + PAGE && i < (int)v.size(); ++i)
            {
                float y = 73 + 18*(i-first);
                if (pos == i) SimpleMenu::RenderHighlight(70,y,228,17);
                write((v[i] == (browsing ? wanted : asked) ? "? " : v[i] == (browsing ? take : give) ? "> " : "") + label(v[i]),
                    76,y+1,0.94f,pos == i ? white() : v[i]<0 ? gold() : grey(),JGETEXT_LEFT,216);
            }
            CardGui::DrawCard(card(v[pos]),Pos(354,127,0.39f,0,255),DrawMode::kNormal,false,false,false,v[pos]<0);
        }
        write(_("Give  ") + label(give),72,189,0.92f,gold(),JGETEXT_LEFT,160);
        write(_("Get  ") + label(take),242,189,0.92f,gold(),JGETEXT_LEFT,164);
        write(otherReady ? with(_("%s confirmed. Review the trade."),link.friendName()) :
            give && abs(give) == abs(take) ? _("Same card on both sides. Choose another.") : status,
            240,205,0.92f,white(),JGETEXT_CENTER,338);
        write(browsing ? ButtonHints::text("{left} / {right}   Switch sides      {prev}/{next}   Page") : ButtonHints::text("{ctrl}   Binder      {prev}/{next}   Page"),240,222,0.9f,grey(),JGETEXT_CENTER,340);
        float x = kPanelX;
        if (!v.empty() && (browsing || !otherReady))
            x = SimpleMenu::RenderButtonHint(JGE_BTN_OK, browsing ? _("Request") : _("Offer"),x,kHintY)+9;
        if (!v.empty())
            x = SimpleMenu::RenderButtonHint(JGE_BTN_CANCEL, browsing ? _("Inspect") : _("Share page"),x,kHintY)+9;
        if (give && take && abs(give) != abs(take))
            x = SimpleMenu::RenderButtonHint(JGE_BTN_PRI, _("Review"),x,kHintY)+9;
        SimpleMenu::RenderButtonHint(JGE_BTN_SEC, _("Cancel"),x,kHintY);
    }
};

#endif
