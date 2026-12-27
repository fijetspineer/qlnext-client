#include "net/protocol.h"
#include <mutex>

// ---- field tables (from retail .rdata @ 0x542220) ---------------------------------
const NetField kEntityFields[58] = {
    {"pos.trTime", 16, 32},
    {"pos.trBase[0]", 24, 0},
    {"pos.trBase[1]", 28, 0},
    {"pos.trDelta[0]", 36, 0},
    {"pos.trDelta[1]", 40, 0},
    {"pos.trBase[2]", 32, 0},
    {"apos.trBase[1]", 68, 0},
    {"pos.trDelta[2]", 44, 0},
    {"apos.trBase[0]", 64, 0},
    {"pos.gravity", 48, 32},
    {"event", 188, 10},
    {"angles2[1]", 140, 0},
    {"eType", 4, 8},
    {"torsoAnim", 220, 8},
    {"eventParm", 192, 8},
    {"legsAnim", 216, 8},
    {"groundEntityNum", 156, 10},
    {"pos.trType", 12, 8},
    {"eFlags", 8, 19},
    {"otherEntityNum", 148, 10},
    {"weapon", 208, 8},
    {"clientNum", 176, 8},
    {"angles[1]", 128, 0},
    {"pos.trDuration", 20, 32},
    {"apos.trType", 52, 8},
    {"origin[0]", 100, 0},
    {"origin[1]", 104, 0},
    {"origin[2]", 108, 0},
    {"solid", 184, 24},
    {"powerups", 196, 16},
    {"modelindex", 168, 8},
    {"otherEntityNum2", 152, 10},
    {"loopSound", 164, 8},
    {"generic1", 224, 8},
    {"origin2[2]", 120, 0},
    {"origin2[0]", 112, 0},
    {"origin2[1]", 116, 0},
    {"modelindex2", 172, 8},
    {"angles[0]", 124, 0},
    {"time", 92, 32},
    {"apos.trTime", 56, 32},
    {"apos.trDuration", 60, 32},
    {"apos.trBase[2]", 72, 0},
    {"apos.trDelta[0]", 76, 0},
    {"apos.trDelta[1]", 80, 0},
    {"apos.trDelta[2]", 84, 0},
    {"apos.gravity", 88, 32},
    {"time2", 96, 32},
    {"angles[2]", 132, 0},
    {"angles2[0]", 136, 0},
    {"angles2[2]", 144, 0},
    {"constantLight", 160, 32},
    {"frame", 180, 16},
    {"jumpTime", 228, 32},
    {"doubleJumped", 232, 1},
    {"health", 200, 16},
    {"armor", 204, 16},
    {"location", 212, 8},
};
const NetField kPlayerFields[58] = {
    {"commandTime", 0, 32},
    {"origin[0]", 20, 0},
    {"origin[1]", 24, 0},
    {"bobCycle", 8, 8},
    {"velocity[0]", 32, 0},
    {"velocity[1]", 36, 0},
    {"viewangles[1]", 164, 0},
    {"viewangles[0]", 160, 0},
    {"weaponTime", 44, -16},
    {"origin[2]", 28, 0},
    {"velocity[2]", 40, 0},
    {"legsTimer", 72, 8},
    {"pm_time", 16, -16},
    {"eventSequence", 108, 16},
    {"torsoAnim", 84, 8},
    {"movementDir", 88, 4},
    {"events[0]", 112, 8},
    {"legsAnim", 76, 8},
    {"events[1]", 116, 8},
    {"pm_flags", 12, 24},
    {"groundEntityNum", 68, 10},
    {"weaponstate", 152, 4},
    {"eFlags", 104, 16},
    {"externalEvent", 128, 10},
    {"gravity", 48, 16},
    {"speed", 52, 16},
    {"delta_angles[1]", 60, 16},
    {"externalEventParm", 132, 8},
    {"viewheight", 172, -8},
    {"damageEvent", 176, 8},
    {"damageYaw", 180, 8},
    {"damagePitch", 184, 8},
    {"damageCount", 188, 8},
    {"generic1", 448, 8},
    {"pm_type", 4, 8},
    {"delta_angles[0]", 56, 16},
    {"delta_angles[2]", 64, 16},
    {"torsoTimer", 80, 12},
    {"eventParms[0]", 120, 8},
    {"eventParms[1]", 124, 8},
    {"clientNum", 136, 8},
    {"weapon", 144, 5},
    {"weaponPrimary", 148, 8},
    {"viewangles[2]", 168, 0},
    {"grapplePoint[0]", 92, 0},
    {"grapplePoint[1]", 96, 0},
    {"grapplePoint[2]", 100, 0},
    {"jumppad_ent", 456, 10},
    {"loopSound", 452, 16},
    {"jumpTime", 460, 32},
    {"doubleJumped", 464, 1},
    {"crouchTime", 468, 32},
    {"crouchSlideTime", 472, 32},
    {"location", 140, 8},
    {"fov", 156, 8},
    {"forwardmove", 476, 8},
    {"rightmove", 477, 8},
    {"upmove", 478, 8},
};

// ---- fixed Huffman code --------------------------------------------------------------
// The wire format uses one static code derived by training an adaptive (FGK) coder on this
// histogram. The trained tree is flattened here into direct lookup tables.
static const i32 kHist[256] = {
    250315, 41193, 6292, 7106, 3730, 3750, 6110, 23283, 33317, 6950, 7838, 9714, 9257, 17259, 3949, 1778, 8288, 1604,
    1590, 1663, 1100, 1213, 1238, 1134, 1749, 1059, 1246, 1149, 1273, 4486, 2805, 3472,
    21819, 1159, 1670, 1066, 1043, 1012, 1053, 1070, 1726, 888, 1180, 850, 960, 780, 1752, 3296, 10630, 4514, 5881,
    2685, 4650, 3837, 2093, 1867, 2584, 1949, 1972, 940, 1134, 1788, 1670, 1206,
    5719, 6128, 7222, 6654, 3710, 3795, 1492, 1524, 2215, 1140, 1355, 971, 2180, 1248, 1328, 1195, 1770, 1078, 1264,
    1266, 1168, 965, 1155, 1186, 1347, 1228, 1529, 1600, 2617, 2048, 2546, 3275,
    2410, 3585, 2504, 2800, 2675, 6146, 3663, 2840, 14253, 3164, 2221, 1687, 3208, 2739, 3512, 4796, 4091, 3515, 5288,
    4016, 7937, 6031, 5360, 3924, 4892, 3743, 4566, 4807, 5852, 6400, 6225, 8291,
    23243, 7838, 7073, 8935, 5437, 4483, 3641, 5256, 5312, 5328, 5370, 3492, 2458, 1694, 1821, 2121, 1916, 1149, 1516,
    1367, 1236, 1029, 1258, 1104, 1245, 1006, 1149, 1025, 1241, 952, 1287, 997,
    1713, 1009, 1187, 879, 1099, 929, 1078, 951, 1656, 930, 1153, 1030, 1262, 1062, 1214, 1060, 1621, 930, 1106, 912,
    1034, 892, 1158, 990, 1175, 850, 1121, 903, 1087, 920, 1144, 1056,
    3462, 2240, 4397, 12136, 7758, 1345, 1307, 3278, 1950, 886, 1023, 1112, 1077, 1042, 1061, 1071, 1484, 1001, 1096,
    915, 1052, 995, 1070, 876, 1111, 851, 1059, 805, 1112, 923, 1103, 817,
    1899, 1872, 976, 841, 1127, 956, 1159, 950, 7791, 954, 1289, 933, 1127, 3207, 1020, 927, 1355, 768, 1040, 745, 952,
    805, 1073, 740, 1013, 805, 1008, 796, 996, 1057, 11457, 13504
};

namespace {
    struct AdaptiveTree {
        static constexpr int kNyt = 256, kInternal = 257;
        struct Node { Node *left, *right, *parent, *next, *prev, **head; int weight, symbol; };
        Node nodes[768]{};
        Node* heads[768]{};
        Node** freeHeads = nullptr;
        Node* loc[258]{};
        int nNodes = 0, nHeads = 0;
        Node *tree, *lhead;

        AdaptiveTree() { tree = lhead = loc[kNyt] = &nodes[nNodes++]; tree->symbol = kNyt; }

        Node** getHead() {
            if (!freeHeads) return &heads[nHeads++];
            Node** h = freeHeads;
            freeHeads = reinterpret_cast<Node**>(*h);
            return h;
        }

        void putHead(Node** h) { *h = reinterpret_cast<Node*>(freeHeads); freeHeads = h; }

        void swapTree(Node* a, Node* b) {
            Node *pa = a->parent, *pb = b->parent;
            if (pa) {
                (pa->left == a ? pa->left : pa->right) = b;
            } else
                tree = b;
            if (pb) {
                (pb->left == b ? pb->left : pb->right) = a;
            } else
                tree = a;
            a->parent = pb;
            b->parent = pa;
        }

        static void swapList(Node* a, Node* b) {
            std::swap(a->next, b->next);
            std::swap(a->prev, b->prev);
            if (a->next == a) a->next = b;
            if (b->next == b) b->next = a;
            if (a->next) a->next->prev = a;
            if (b->next) b->next->prev = b;
            if (a->prev) a->prev->next = a;
            if (b->prev) b->prev->next = b;
        }

        void increment(Node* n) {
            if (!n) return;
            if (n->next && n->next->weight == n->weight) {
                Node* l = *n->head;
                if (l != n->parent) swapTree(l, n);
                swapList(l, n);
            }
            if (n->prev && n->prev->weight == n->weight)
                *n->head = n->prev;
            else {
                *n->head = nullptr;
                putHead(n->head);
            }
            n->weight++;
            if (n->next && n->next->weight == n->weight)
                n->head = n->next->head;
            else {
                n->head = getHead();
                *n->head = n;
            }
            if (n->parent) {
                increment(n->parent);
                if (n->prev == n->parent) {
                    swapList(n, n->parent);
                    if (*n->head == n) *n->head = n->parent;
                }
            }
        }

        void link(Node* n) {   // insert directly after the list head with weight 1
            n->weight = 1;
            n->next = lhead->next;
            if (lhead->next) {
                lhead->next->prev = n;
                if (lhead->next->weight == 1)
                    n->head = lhead->next->head;
                else {
                    n->head = getHead();
                    *n->head = n;
                }
            } else {
                n->head = getHead();
                *n->head = n;
            }
            lhead->next = n;
            n->prev = lhead;
        }

        void add(int ch) {
            if (loc[ch]) { increment(loc[ch]); return; }
            Node *leaf = &nodes[nNodes++], *inner = &nodes[nNodes++];
            inner->symbol = kInternal;
            link(inner);
            leaf->symbol = ch;
            link(leaf);
            if (lhead->parent) {
                (lhead->parent->left == lhead ? lhead->parent->left : lhead->parent->right) = inner;
            } else
                tree = inner;
            inner->right = leaf;
            inner->left = lhead;
            inner->parent = lhead->parent;
            lhead->parent = leaf->parent = inner;
            loc[ch] = leaf;
            increment(inner->parent);
        }
    };

    constexpr int kPeek = 11;
    struct DecodeEntry { u16 symbol; u8 len; };
    DecodeEntry s_fast[1 << kPeek];
    u32 s_code[257];
    u8 s_len[257];
    // only for codes longer than kPeek
    struct SlowNode { i16 child[2]; } s_slow[600];
    int s_slowRoot;

    int flatten(AdaptiveTree::Node* n, u32 code, int len, int& count) {
        if (n->symbol != AdaptiveTree::kInternal) {
            s_code[n->symbol] = code;
            s_len[n->symbol] = u8(len);
            if (len <= kPeek)
                for (u32 i = code; i < (1u << kPeek); i += 1u << len) s_fast[i] = {u16(n->symbol), u8(len)};
            return -(n->symbol + 1);
        }
        int id = count++;
        int l = flatten(n->left, code, len + 1, count), r = flatten(n->right, code | (1u << len), len + 1, count);
        s_slow[id] = {{i16(l), i16(r)}};
        return id;
    }
}

void huffmanInit() {
    static std::once_flag once;
    std::call_once(once, [] {
        auto t = std::make_unique<AdaptiveTree>();
        for (int i = 0; i < 256; i++) for (int j = 0; j < kHist[i]; j++) t->add(i);
        int count = 0;
        s_slowRoot = flatten(t->tree, 0, 0, count);
    });
}

void huffmanAdaptiveCompress(std::vector<u8>& d, size_t off) {
    if (d.size() <= off) return;
    size_t n = d.size() - off;
    std::vector<u8> out{u8(n >> 8), u8(n)};
    size_t bit = 16;
    auto t = std::make_unique<AdaptiveTree>();
    auto put = [&](int b) {
        if (!(bit & 7)) out.push_back(0);
        out[bit >> 3] |= u8(b << (bit & 7));
        bit++;
    };
    auto path = [&](AdaptiveTree::Node* x) {
        std::vector<int> p;
        for (; x->parent; x = x->parent) p.push_back(x->parent->right == x);
        for (size_t i = p.size(); i-- > 0;) put(p[i]);
    };
    for (size_t i = 0; i < n; i++) {
        int c = d[off + i];
        if (t->loc[c])
            path(t->loc[c]);
        else {
            path(t->loc[AdaptiveTree::kNyt]);
            for (int k = 7; k >= 0; k--) put((c >> k) & 1);
        }
        t->add(c);
    }
    bit += 8;
    out.resize(bit >> 3);
    d.resize(off);
    d.insert(d.end(), out.begin(), out.end());
}

void huffmanAdaptiveDecompress(std::vector<u8>& d, size_t off) {
    if (d.size() < off + 2) return;
    std::vector<u8> in(d.begin() + long(off), d.end()), out;
    size_t n = size_t(in[0]) << 8 | in[1], bit = 16;
    auto t = std::make_unique<AdaptiveTree>();
    auto get = [&] {
        int b = (bit >> 3) < in.size() ? (in[bit >> 3] >> (bit & 7)) & 1 : 0;
        bit++;
        return b;
    };
    while (out.size() < n && (bit >> 3) <= in.size()) {
        auto* x = t->tree;
        while (x && x->symbol == AdaptiveTree::kInternal) x = get() ? x->right : x->left;
        if (!x) break;
        int c = x->symbol;
        if (c == AdaptiveTree::kNyt) {
            c = 0;
            for (int k = 0; k < 8; k++) c = c << 1 | get();
        }
        out.push_back(u8(c));
        t->add(c);
    }
    d.resize(off);
    d.insert(d.end(), out.begin(), out.end());
}

static inline u64 peek64(const u8* d, int bit, int bytes) {
    int b = bit >> 3;
    u64 v = 0;
    if (b + 8 <= bytes)
        memcpy(&v, d + b, 8);
    else if (b < bytes)
        memcpy(&v, d + b, size_t(bytes - b));
    return v >> (bit & 7);
}

i32 Msg::readBits(int bits) {
    const bool sign = bits < 0;
    if (sign) bits = -bits;
    if ((bit >> 3) > curSize) { overflow = true; return sign ? -1 : 0; }
    u32 v = 0;
    int got = 0;
    if (int raw = bits & 7) {
        v = u32(peek64(data, bit, curSize)) & ((1u << raw) - 1);
        bit += raw;
        got = raw;
    }
    for (; got < bits; got += 8) {
        u64 w = peek64(data, bit, curSize);
        DecodeEntry e = s_fast[w & ((1u << kPeek) - 1)];
        int sym;
        if (e.len) {
            sym = e.symbol;
            bit += e.len;
        } else {
            int n = s_slowRoot;
            while (n >= 0) {
                n = s_slow[n].child[w & 1];
                w >>= 1;
                bit++;
            }
            sym = -n - 1;
        }
        v |= u32(sym & 255) << got;
    }
    if (sign && bits < 32 && (v & (1u << (bits - 1)))) v |= ~((1u << bits) - 1);
    return i32(v);
}

void Msg::writeBits(i32 value, int bits) {
    if (bits < 0) bits = -bits;
    u32 v = u32(value);
    if (bits < 32) v &= (1u << bits) - 1;
    if (maxSize - (bit >> 3) < 16) { overflow = true; return; }
    auto put = [&](u32 b) {
        if (b)
            data[bit >> 3] |= u8(1 << (bit & 7));
        else
            data[bit >> 3] &= u8(~(1 << (bit & 7)));
        bit++;
    };
    int raw = bits & 7;
    for (int i = 0; i < raw; i++) { put(v & 1); v >>= 1; }
    for (int i = raw; i < bits; i += 8) {
        int s = v & 255;
        v >>= 8;
        for (int k = 0; k < s_len[s]; k++) put((s_code[s] >> k) & 1);
    }
    curSize = (bit >> 3) + 1;
}

void Msg::writeString(std::string_view s, int cap) {
    if (int(s.size()) >= cap) s = {};
    for (char c : s) writeByte(c == '%' ? '.' : u8(c));   // the rest goes out as it is, like in the original (0x4d4e60): names and chat are UTF-8
    writeByte(0);
}

std::string Msg::readString(int cap) {
    std::string r;
    while (int(r.size()) < cap - 1 && !overflow) {
        int c = readByte();
        if (c <= 0) break;
        r += char(c == '%' ? '.' : c);
    }
    return r;
}

u32 hashReliable(std::string_view s, int maxlen) {
    // Matches retail MSG_HashKey (0x4c9160): raw signed bytes (no >127/'%' rewrite) and signed arithmetic shifts.
    i32 h = 0;
    for (int i = 0; i < maxlen && i < int(s.size()) && s[size_t(i)]; i++)
        h += i32(i8(s[size_t(i)])) * (119 + i);
    return u32(h ^ (h >> 10) ^ (h >> 20));
}

void Msg::writeUsercmd(u32 key, const Usercmd& f, const Usercmd& t) {
    int dt = t.serverTime - f.serverTime;
    if (dt < 256) {
        writeBits(1, 1);
        writeBits(dt, 8);
    } else {
        writeBits(0, 1);
        writeBits(t.serverTime, 32);
    }
    if (!memcmp(f.angles, t.angles, sizeof f.angles) && f.buttons == t.buttons && f.weapon == t.weapon
        && f.weaponPrimary == t.weaponPrimary && f.fov == t.fov && f.forwardmove == t.forwardmove
        && f.rightmove == t.rightmove && f.upmove == t.upmove) {
        writeBits(0, 1);
        return;
    }
    key ^= u32(t.serverTime);
    writeBits(1, 1);
    auto d = [&](int a, int b, int bits) {
        if (a == b)
            writeBits(0, 1);
        else {
            writeBits(1, 1);
            writeBits(i32(u32(b) ^ key), bits);
        }
    };
    for (int i = 0; i < 3; i++) d(f.angles[i], t.angles[i], 16);
    d(f.forwardmove, t.forwardmove, 8);
    d(f.rightmove, t.rightmove, 8);
    d(f.upmove, t.upmove, 8);
    d(f.buttons, t.buttons, 16);
    d(f.weapon, t.weapon, 8);
    d(f.weaponPrimary, t.weaponPrimary, 8);
    d(f.fov, t.fov, 8);
}

void Msg::readFields(void* to, const void* fields, int count, int lc, bool entity) {
    const NetField* f = static_cast<const NetField*>(fields);
    if (lc > count) { overflow = true; return; }
    for (int i = 0; i < lc; i++, f++) {
        if (!readBits(1)) continue;
        u8* dst = static_cast<u8*>(to) + f->offset;
        if (f->bits == 0) {
            float v = 0;
            if (entity && !readBits(1)) { memcpy(dst, &v, 4); continue; }
            if (!readBits(1))
                v = float(readBits(13) - 4096);
            else {
                i32 raw = readBits(32);
                memcpy(&v, &raw, 4);
            }
            memcpy(dst, &v, 4);
        } else {
            i32 v = 0;
            if (!entity || readBits(1)) v = readBits(f->bits);
            if (!entity && f->offset >= 476)
                *dst = u8(v);
            else
                memcpy(dst, &v, 4);
        }
    }
}

bool Msg::readDeltaEntity(const EntityState& from, EntityState& to, int number) {
    if (readBits(1)) {
        to = EntityState{};
        to.number = kEntNone;
        return false;
    }
    to = from;
    to.number = number;
    if (!readBits(1)) return true;
    readFields(&to, kEntityFields, 58, readByte(), true);
    return true;
}

void Msg::readDeltaPlayer(const PlayerState* from, PlayerState& to) {
    if (from)
        to = *from;
    else
        to = PlayerState{};
    readFields(&to, kPlayerFields, 58, readByte(), false);
    if (!readBits(1)) return;
    auto arr = [&](i32* a, bool wide) {
        if (!readBits(1)) return;
        int mask = readBits(16);
        for (int i = 0; i < 16; i++) if (mask & (1 << i)) a[i] = wide ? readLong() : readShort();
    };
    arr(to.stats, false);
    arr(to.persistant, false);
    arr(to.ammo, false);
    arr(to.powerups, true);
}

// ---- server messages ---------------------------------------------------------------------
void ServerMessageParser::reset() {
    gs = Gamestate{};
    for (auto& s : snaps) s = Snapshot{};
    serverCommandSequence = reliableAcknowledge = 0;
    error.clear();
    for (auto& r : raw_) r.clear();
    big_.clear();
}

bool ServerMessageParser::parse(Msg& m, int messageNum, MessageSink& sink) {
    error.clear();
    reliableAcknowledge = m.readLong();
    for (;;) {
        if (m.overflow || (m.bit >> 3) > m.curSize) return fail("read past end of message");
        int op = m.readByte();
        switch (op) {
        case svc_EOF: return true;
        case svc_nop: break;
        case svc_serverCommand: {
            int seq = m.readLong();
            std::string s = m.readString();
            if (seq > serverCommandSequence) {
                serverCommandSequence = seq;
                raw_[size_t(seq & (kMaxReliable - 1))] = s;
                if (s.starts_with("bcs") && s.size() > 5) {   // bcs0 starts, bcs1 continues, bcs2 finishes a long configstring
                    size_t q = s.find('"'), e = s.rfind('"');
                    std::string part = q != s.npos && e > q ? s.substr(q + 1, e - q - 1) : "";
                    if (s[3] == '0')
                        big_ = "cs " + s.substr(5, q == s.npos ? 0 : q - 5) + "\"" + part;
                    else if (big_.size() < 1u << 17)   // one that never ends must not fill the memory
                        big_ += part;
                    if (s[3] == '2') { big_ += '"'; sink.onServerCommand(seq, big_); }
                } else
                    sink.onServerCommand(seq, s);
            }
            break;
        }
        case svc_gamestate:
            if (!parseGamestate(m, sink)) return false;
            break;
        case svc_snapshot:
            if (!parseSnapshot(m, messageNum, sink)) return false;
            break;
        case svc_download: return fail("unexpected in-band download");
        default: return fail(strf("illegible server message op %d at bit %d/%d", op, m.bit, m.curSize * 8));
        }
    }
}

bool ServerMessageParser::parseGamestate(Msg& m, MessageSink& sink) {
    gs = Gamestate{};
    for (auto& s : snaps) s = Snapshot{};
    gs.serverCommandSequence = serverCommandSequence = m.readLong();
    for (;;) {
        int op = m.readByte();
        if (op == svc_EOF) break;
        if (op == svc_configstring) {
            int i = m.readShort();
            if (i < 0 || i >= kMaxConfigstrings) return fail("configstring index out of range");
            gs.cs[size_t(i)] = m.readString(8192);
        } else if (op == svc_baseline) {
            int n = m.readBits(10);
            EntityState nul{};
            m.readDeltaEntity(nul, gs.baselines[size_t(n)], n);
        } else
            return fail(strf("bad op %d inside gamestate", op));
        if (m.overflow) return fail("gamestate overflow");
    }
    gs.clientNum = m.readLong();
    gs.checksumFeed = m.readLong();
    sink.onGamestate();
    return true;
}

bool ServerMessageParser::parseSnapshot(Msg& m, int messageNum, MessageSink& sink) {
    Snapshot n;
    n.serverTime = m.readLong();
    n.messageNum = messageNum;
    int d = m.readByte();
    n.deltaNum = d ? messageNum - d : -1;
    n.snapFlags = m.readByte();
    int areaLen = m.readByte();
    if (areaLen > 32) return fail("bad areamask size");
    for (int i = 0; i < areaLen; i++) n.areamask[i] = u8(m.readByte());
    const Snapshot* old = nullptr;
    if (d) {
        const Snapshot& o = snaps[size_t(n.deltaNum & (kPacketBackup - 1))];
        // otherwise the frame is unusable but must still be consumed
        if (o.valid && o.messageNum == n.deltaNum) old = &o;
    }
    n.valid = !d || old;
    m.readDeltaPlayer(old ? &old->ps : nullptr, n.ps);

    static const std::vector<EntityState> none;
    const auto& prev = old ? old->entities : none;
    size_t oi = 0;
    n.entities.reserve(prev.size() + 16);
    for (;;) {
        int num = m.readBits(10);
        if (num == kEntNone) break;
        if (m.overflow) return fail("entity list overflow");
        while (oi < prev.size() && prev[oi].number < num) n.entities.push_back(prev[oi++]);
        EntityState e;
        if (oi < prev.size() && prev[oi].number == num) {
            if (m.readDeltaEntity(prev[oi], e, num)) n.entities.push_back(e);
            oi++;
        } else if (m.readDeltaEntity(gs.baselines[size_t(num)], e, num))
            n.entities.push_back(e);
    }
    while (oi < prev.size()) n.entities.push_back(prev[oi++]);
    if (!n.valid) return true;
    Snapshot& slot = snaps[size_t(messageNum & (kPacketBackup - 1))];
    slot = std::move(n);
    sink.onSnapshot(slot);
    return true;
}

// ---- trajectories ------------------------------------------------------------------------------
static float s_gravity = 800;
void setWorldGravity(float g) { s_gravity = g; }

// Only the last kind brings its own gravity, and as a floating point number.
static float fallOf(const Trajectory& t) {
    float g = s_gravity;
    if (t.trType == TR_ACCELERATE) memcpy(&g, &t.gravity, 4);
    return g;
}

Vec3 evalTrajectory(const Trajectory& t, double at) {
    float dt;
    switch (t.trType) {
    case TR_LINEAR: return t.trBase + t.trDelta * float((at - t.trTime) * 0.001);
    case TR_LINEAR_STOP:
        dt = float((std::min(at, double(t.trTime) + t.trDuration) - t.trTime) * 0.001);
        return t.trBase + t.trDelta * std::max(dt, 0.0f);
    case TR_SINE: return t.trBase + t.trDelta * std::sin(float((at - t.trTime) / std::max(t.trDuration, 1)) * 2 * kPi);
    case TR_GRAVITY:
    case TR_ACCELERATE: {
        dt = float((at - t.trTime) * 0.001);
        Vec3 r = t.trBase + t.trDelta * dt;
        r.z -= 0.5f * fallOf(t) * dt * dt;
        return r;
    }
    default: return t.trBase;
    }
}

Vec3 evalTrajectoryDelta(const Trajectory& t, double at) {
    switch (t.trType) {
    case TR_LINEAR: return t.trDelta;
    case TR_LINEAR_STOP: return at > double(t.trTime) + t.trDuration ? Vec3{} : t.trDelta;
    case TR_SINE: return t.trDelta * (std::cos(float((at - t.trTime) / std::max(t.trDuration, 1)) * 2 * kPi) * 0.5f);
    case TR_GRAVITY:
    case TR_ACCELERATE: {
        Vec3 r = t.trDelta;
        r.z -= fallOf(t) * float((at - t.trTime) * 0.001);
        return r;
    }
    default: return {};
    }
}
