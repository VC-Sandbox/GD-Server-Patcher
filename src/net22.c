/* SPDX-License-Identifier: GPL-3.0-only
 * Request/response translation for Geometry Dash 2.11/2.113 (default), 2.0 (-DGD20) and 1.9 (-DGD20 -DGD19), 32-bit Windows.
 * Linked into a new section of the exe by patch.py. Rewrites every request the
 * client sends to the game server into the form 2.209 sends, and replies back where the client needs it.
 * Addresses in comments are virtual addresses of the 2.11 build (binaryVersion 34) unless marked; patch.py passes them to the linker. */
typedef unsigned char u8; typedef unsigned int u32; typedef unsigned long long u64;
#define FAST __attribute__((fastcall))
#define THIS __attribute__((thiscall))

typedef struct { union { char b[16]; char *p; } u; u32 len, cap; } str;   /* MSVC 2013 std::string */
#define STR(s) ((s)->cap >= 16 ? (s)->u.p : (s)->u.b)

#ifdef MOD      /* inside a DLL (geode-mod/mod.c): everything of the exe is found through its base address */
extern u8 *gameBase;
#define AT(rva) (*(void **)(gameBase + (rva)))
#define FN(type, rva) ((type)(gameBase + (rva)))
#define iat_new            ((void *(*)(u32))AT(RVA_new))
#define iat_delete         ((void (*)(void *))AT(RVA_delete))
#define iat_rand           ((int (*)(void))AT(RVA_rand))
#define iat_filetime       ((void (__attribute__((stdcall)) *)(u64 *))AT(RVA_filetime))
#define iat_setUrl         ((THIS void (*)(void *, const char *))AT(RVA_setUrl))
#define iat_setRequestData ((THIS void (*)(void *, const char *, u32))AT(RVA_setRequestData))
#define gameManager        FN(u8 *(*)(void), RVA_gameManager)
#define accountManager     FN(u8 *(*)(void), RVA_accountManager)
#define responseString     FN(FAST str *(*)(str *, u8 *), RVA_responseString)
void *sendRequestPtr;
#define SEND_REQUEST "*_sendRequestPtr"
#else
/* imports of the exe (IAT slots) */
extern void *(*iat_new)(u32);
extern void (*iat_delete)(void *);
extern int (*iat_rand)(void);
extern void (__attribute__((stdcall)) *iat_filetime)(u64 *);
extern THIS void (*iat_setUrl)(void *, const char *);
extern THIS void (*iat_setRequestData)(void *, const char *, u32);
/* functions and data of the exe */
extern u8 *gameManager(void);
extern u8 *accountManager(void);
extern FAST str *responseString(str *out, u8 *response) __asm__("_responseString");
#ifdef GD20
extern THIS void sendAccount(void *mgr, str url, str body, str tag, int type);
extern THIS void accountCallback(void *mgr, void *client, u8 *resp);
extern void likeLayer(void);
#ifdef GD19
extern str *(*iat_decompress)(str *out, str in, int flag);   /* cdecl; frees "in" */
#endif
#else
extern void sendRequest(void);
#define SEND_REQUEST "_sendRequest"
#endif
#endif

/* CCHttpRequest / CCHttpResponse of each version's libExtensions.dll */
#ifdef GD20
#define REQ_URL(r)  ((str *)((r) + 0x1c))
#define REQ_TYPE(r) (*(int *)((r) + 0x70))
#define RESP_REQ(r) (*(u8 **)((r) + 0x18))
#define RESP_OK(r)  ((r)[0x1c])
#ifdef GD19
#define TYPE_SYNC 0x16
#else
#define TYPE_SYNC 0x15
#endif
#else
#define REQ_URL(r)  ((str *)((r) + 0x24))
#define REQ_TYPE(r) (*(int *)((r) + 0x78))
#define RESP_REQ(r) (*(u8 **)((r) + 0x20))
#define RESP_OK(r)  ((r)[0x24])
#endif
#ifdef GD19
#define TYPE_USERSCORE 0x0b      /* 1.9 45c4cb */
#else
#define TYPE_USERSCORE 0x0a      /* 2.113 4ae119, 2.0 485b34 */
#endif

/* set by patch.py --allow-cloud-save */
volatile u8 allowCloudSave = 0;
u8 *volatile scoreLevel = 0;
volatile int likeLevel = 0;

/* ---- small helpers ---- */
static u32 slen(const char *s) { u32 n = 0; while (s[n]) n++; return n; }
static int same(const char *a, const char *b, u32 n) { while (n--) if (*a++ != *b++) return 0; return 1; }
static int starts(const char *a, const char *b) { while (*b) if (*a++ != *b++) return 0; return 1; }
static const char *find(const char *h, const char *n) { for (; *h; h++) if (starts(h, n)) return h; return 0; }
static const char *findLast(const char *h, const char *n) { const char *r = 0; while ((h = find(h, n))) r = h++; return r; }
static const char *fieldEnd(const char *p) { while (*p && *p != '&') p++; return p; }
static int toInt(const char *s) { int n = 0, neg = *s == '-'; if (neg) s++; while (*s >= '0' && *s <= '9') n = n * 10 + (*s++ - '0'); return neg ? -n : n; }

static void setStr(str *s, const char *t, u32 n) { char *d = STR(s); u32 i; for (i = 0; i < n; i++) d[i] = t[i]; d[n] = 0; s->len = n; }

typedef struct { char *p; u32 n; } buf;
static void putn(buf *b, const char *s, u32 n) { char *d = b->p + b->n; b->n += n; while (n--) *d++ = *s++; }
static void put(buf *b, const char *s) { putn(b, s, slen(s)); }
static void putu(buf *b, u64 v) { char t[24]; u32 i = 24; do { t[--i] = '0' + (char)(v % 10); v /= 10; } while (v); putn(b, t + i, 24 - i); }
static void puti(buf *b, int v) { if (v < 0) { put(b, "-"); putu(b, (u32)-(u32)v); } else putu(b, (u32)v); }
static u32 rnd(void) { return ((u32)iat_rand() << 15) ^ (u32)iat_rand(); }
static u64 unixTime(void) { u64 t; iat_filetime(&t); return t / 10000000ull - 11644473600ull; }

static const char B64[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_";
static void putb64(buf *b, const u8 *s, u32 n) {
    char *d = b->p + b->n; u32 i;
    for (i = 0; i < n; i += 3) {
        u32 v = s[i] << 16 | (i + 1 < n ? s[i + 1] << 8 : 0) | (i + 2 < n ? s[i + 2] : 0);
        *d++ = B64[v >> 18]; *d++ = B64[v >> 12 & 63];
        *d++ = i + 1 < n ? B64[v >> 6 & 63] : '='; *d++ = i + 2 < n ? B64[v & 63] : '=';
    }
    b->n = (u32)(d - b->p);
}
static u32 unb64(u8 *d, const char *s, u32 n) {
    u32 v = 0, bits = 0, o = 0;
    while (n--) {
        char c = *s++; int x;
        if (c >= 'A' && c <= 'Z') x = c - 'A'; else if (c >= 'a' && c <= 'z') x = c - 'a' + 26;
        else if (c >= '0' && c <= '9') x = c - '0' + 52; else if (c == '-' || c == '+') x = 62;
        else if (c == '_' || c == '/') x = 63; else break;
        v = v << 6 | (u32)x; bits += 6;
        if (bits >= 8) { bits -= 8; d[o++] = (u8)(v >> bits); }
    }
    return o;
}

static u32 rol(u32 x, int n) { return x << n | x >> (32 - n); }
/* lowercase hex SHA-1 of n bytes at m; m needs 72 spare bytes behind them */
static void sha1hex(char *out, u8 *m, u32 n) {
    static const char hex[] = "0123456789abcdef";
    u32 h[5] = { 0x67452301, 0xefcdab89, 0x98badcfe, 0x10325476, 0xc3d2e1f0 }, w[80], i = n, j, total;
    m[i++] = 0x80;
    while (i % 64 != 60) m[i++] = 0;
    m[i++] = (u8)(n >> 21); m[i++] = (u8)(n >> 13); m[i++] = (u8)(n >> 5); m[i++] = (u8)(n << 3);
    total = i;
    for (j = 0; j < total; j += 64) {
        u32 a = h[0], c1 = h[1], c = h[2], d = h[3], e = h[4];
        for (i = 0; i < 16; i++) w[i] = (u32)m[j + i * 4] << 24 | m[j + i * 4 + 1] << 16 | m[j + i * 4 + 2] << 8 | m[j + i * 4 + 3];
        for (; i < 80; i++) w[i] = rol(w[i - 3] ^ w[i - 8] ^ w[i - 14] ^ w[i - 16], 1);
        for (i = 0; i < 80; i++) {
            u32 f, k, t;
            if (i < 20) f = (c1 & c) | (~c1 & d), k = 0x5a827999; else if (i < 40) f = c1 ^ c ^ d, k = 0x6ed9eba1;
            else if (i < 60) f = (c1 & c) | (c1 & d) | (c & d), k = 0x8f1bbcdc; else f = c1 ^ c ^ d, k = 0xca62c1d6;
            t = rol(a, 5) + f + e + k + w[i]; e = d; d = c; c = rol(c1, 30); c1 = a; a = t;
        }
        h[0] += a; h[1] += c1; h[2] += c; h[3] += d; h[4] += e;
    }
    for (i = 0; i < 40; i++) out[i] = hex[h[i / 8] >> (28 - i % 8 * 4) & 15];
}
/* gjp2: SHA-1 of password + salt (2.209: 14030a0b0) */
static void putgjp2(buf *b, const char *pw, u32 n) {
    u8 m[288]; buf t;
    if (!n || n > 180) return;
    t.p = (char *)m; t.n = 0; putn(&t, pw, n); put(&t, "mI29fmAnxgTs");
    sha1hex(b->p + b->n, m, t.n); b->n += 40;
}

/* ---- client state ---- */
#ifdef GD20
static int accountID(void) { return *(int *)(accountManager() + 0x11c); }
#ifdef GD19
static int userID(void) { return *(int *)(gameManager() + 0x188); }
#define UDID     ((str *)(gameManager() + 0x158))
#else
static int userID(void) { return *(int *)(gameManager() + 0x198); }
#define UDID     ((str *)(gameManager() + 0x168))
#endif
#define PASSWORD ((str *)(accountManager() + 0xec))
#else
static int accountID(void) { u8 *a = accountManager(); return *(int *)(a + 0x120) - *(int *)(a + 0x124); }
static int userID(void) { u8 *g = gameManager(); return *(int *)(g + 0x1b4) - *(int *)(g + 0x1b8); }
#define UDID     ((str *)(gameManager() + 0x180))
#define PASSWORD ((str *)(accountManager() + 0xf0))
#endif

/* the parameters 2.209 puts first (1402264e0) */
static void putBase(buf *b) {
    str *udid = UDID, *pw = PASSWORD; int id = accountID();
    put(b, "gameVersion=22&binaryVersion=51&udid="); putn(b, STR(udid), udid->len);
    put(b, "&uuid="); puti(b, userID()); put(b, "&dvs=3");
    if (id > 0 && pw->len) { put(b, "&accountID="); puti(b, id); put(b, "&gjp2="); putgjp2(b, STR(pw), pw->len); }
}
static const char *skip(const char *p, const char *key) {
    if (!starts(p, key)) return p;
    p = fieldEnd(p); return *p ? p + 1 : p;
}
/* 2.113 has two builders (4a6060, 4a6220) and 2.0 one (481ca0), with several layouts; returns what follows them.
 * accountID is only ours when gjp follows: getGJAccountComments20 has the profile's there. */
static const char *skipBase(const char *p) {
    p = skip(p, "gameVersion="); p = skip(p, "binaryVersion="); p = skip(p, "gdw=");
    if (starts(p, "accountID=") && starts(fieldEnd(p), "&gjp=")) { p = skip(p, "accountID="); p = skip(p, "gjp="); }
    p = skip(p, "udid="); return skip(p, "uuid=");
}

/* copy up to key (which starts with '&'); returns the position of key, or 0 and copies nothing */
static const char *copyTo(buf *b, const char *p, const char *key) {
    const char *q = find(p, key);
    if (q) putn(b, p, (u32)(q - p));
    return q;
}
static const char *insertBefore(buf *b, const char *p, const char *key, const char *what) {
    const char *q = copyTo(b, p, key);
    if (!q) return p;
    put(b, what); return q;
}

static void rewriteTail(buf *b, const char *name, const char *t);
#ifdef GD20
/* ---- checksums 2.1 added; 2.0 sends none of them ---- */
/* &<field>= base64(xor(sha1hex(text + salt), key)); text has 100 spare bytes */
static void putSum(buf *b, const char *field, buf *text, const char *salt, const char *key) {
    char h[40]; u32 i;
    put(text, salt); sha1hex(h, (u8 *)text->p, text->n);
    for (i = 0; i < 40; i++) h[i] ^= key[i % 5];
    put(b, field); putb64(b, (u8 *)h, 40);
}
static void putRandom(buf *b, buf *text) {              /* &rs= and the same ten characters into the text */
    u32 i;
    put(b, "&rs=");
    for (i = 0; i < 10; i++) { char c = B64[rnd() % 62]; putn(b, &c, 1); putn(text, &c, 1); }
}
static void putIdentity(buf *text) {                    /* the same values as in putBase */
    str *udid = UDID;
    puti(text, accountID() > 0 && PASSWORD->len ? accountID() : 0);
    putn(text, STR(udid), udid->len); puti(text, userID());
}
/* value of "&key=" (or of "key=" at the start) */
static u32 field(const char *t, const char *key, const char **v) {
    const char *q = starts(t, key + 1) ? t - 1 : find(t, key);
    if (!q) { *v = ""; return 0; }
    *v = q + slen(key); return (u32)(fieldEnd(*v) - *v);
}
static void putField(buf *b, const char *t, const char *key) { const char *v; u32 n = field(t, key, &v); putn(b, v, n); }

static void rewrite20(buf *b, const char *name, const char *t) {
    const char *q, *v; buf x; u32 n, i;
    x.p = iat_new(slen(t) + 400); x.n = 0;
    if (starts(name, "uploadGJLevel21.php")) {
        if ((q = find(t, "&requestedStars="))) {
            q = fieldEnd(q + 1); putn(b, t, (u32)(q - t)); t = q;
            put(b, "&unlisted=0&wt=0&wt2=0&ldm=0&ts=0&notify=0&ct="); putu(b, unixTime());
            put(b, "&bs=1,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0");
        }
        if ((q = copyTo(b, t, "&levelString="))) {
            t = q; n = field(t, "&levelString=", &v);
            put(b, "&seed="); for (i = 0; i < 10; i++) { char c = B64[rnd() % 62]; putn(b, &c, 1); }
            if (n < 50) putn(&x, v, n); else for (i = 0; i < 50; i++) putn(&x, v + i * (n / 50), 1);
            putSum(b, "&seed2=", &x, "xI25fpAapCQg", "41274");
        }
        if ((q = copyTo(b, t, "&levelInfo="))) { put(b, "&lrs="); t = q + 11; }
        put(b, t);
    } else if (starts(name, "getGJLevels21.php")) {
        t = insertBefore(b, t, "&featured=", "&onlyCompleted=0");
        if ((q = find(t, "&twoPlayer="))) { q = fieldEnd(q + 1); putn(b, t, (u32)(q - t)); put(b, "&coins=0"); t = q; }
        put(b, t);
    } else if (starts(name, "downloadGJLevel22.php")) {
        if ((q = copyTo(b, t, "&extras="))) t = fieldEnd(q + 1);
        if ((q = copyTo(b, t, "&gameVersion="))) { put(b, "&gameVersion=22"); t = fieldEnd(q + 1); }
        put(b, t);
        q = b->p; b->p[b->n] = 0;
        if (find(q, "&inc=1&")) {
            putField(&x, q, "&levelID="); put(&x, "1"); putRandom(b, &x); putIdentity(&x);
            putSum(b, "&chk=", &x, "xI25fpAapCQg", "41274");
        }
    } else if (starts(name, "rateGJStars211.php")) {
        put(b, t); putField(&x, t, "&levelID="); putField(&x, t, "&stars="); putRandom(b, &x); putIdentity(&x);
        putSum(b, "&chk=", &x, "ysg6pUrtjn0J", "58281");
    } else if (starts(name, "updateGJUserScore22.php")) {
        /* only when not logged in: 2.0 needs the user ID in the reply before it loads comments. */
        static const char *const f[][2] = { { "&stars=", "&moons=0" }, { "&demons=", "&diamonds=0" }, { "&icon=", "" }, { "&color1=", "" },
            { "&color2=", "&color3=0" }, { "&iconType=", "" }, { "&coins=", "" }, { "&userCoins=", "" }, { "&special=", "&gameVersion=22&secret=Wmfd2893gb7" } };
        static const char *const sum[] = { "&userCoins=", "&demons=", "&stars=", "&coins=", "&iconType=", "&icon=" };
        put(b, "userName="); putField(b, t, "&userName=");
        for (i = 0; i < sizeof f / sizeof *f; i++) { put(b, f[i][0]); putField(b, t, f[i][0]); put(b, f[i][1]); }
        put(b, "&accIcon=1&accShip=1&accBall=1&accBird=1&accDart=1&accRobot=1&accGlow=0&accSpider=1&accExplosion=1&accSwing=1&accJetpack=1&seed=");
        for (i = 0; i < 10; i++) { char c = B64[rnd() % 62]; putn(b, &c, 1); }
        put(&x, "0"); for (i = 0; i < sizeof sum / sizeof *sum; i++) putField(&x, t, sum[i]);
        put(&x, "0" "111111" "0" "11");                   /* diamonds, the six icons, glow, spider, explosion */
        putSum(b, "&seed2=", &x, "xI35fsAapCRg", "85271");
    } else if (starts(name, "getGJMapPacks21.php")) {
        if ((q = copyTo(b, t, "&isVerify="))) t = fieldEnd(q + 1);
        put(b, t);
    } else if (starts(name, "getGJComments21.php")) {
        put(b, "page="); putField(b, t, "&page="); put(b, "&total="); putField(b, t, "&total=");
        put(b, "&secret=Wmfd2893gb7&mode=0&levelID="); putField(b, t, "&levelID=");
    } else if (starts(name, "uploadGJComment21.php") || starts(name, "uploadGJAccComment20.php")) {
        put(b, t); putField(&x, t, "&userName="); putField(&x, t, "&comment=");
        if (field(t, "&levelID=", &v)) putField(&x, t, "&levelID="); else put(&x, "0");
        put(&x, "0"); if (field(t, "&cType=", &v)) putField(&x, t, "&cType="); else put(&x, "0");
        putSum(b, "&chk=", &x, "xPT6iUrtws0J", "29481");
    } else if (starts(name, "likeGJItem211.php")) {       /* special: level of a comment, profile of a profile comment */
        int type, special = 0;
        field(t, "&type=", &v); type = toInt(v);
        if (type == 2) special = likeLevel; else if (type == 3) { field(t, "&accountID=", &v); special = toInt(v); }
        q = find(t, "&accountID="); putn(b, t, q ? (u32)(q - t) : slen(t));
        put(b, "&special="); puti(b, special);
        puti(&x, special); putField(&x, t, "&itemID="); putField(&x, t, "&like="); putField(&x, t, "&type=");
        putRandom(b, &x); putIdentity(&x);
        putSum(b, "&chk=", &x, "ysg6pUrtjn0J", "58281");
    } else {
        rewriteTail(b, name, t);
    }
    iat_delete(x.p);
}

/* 2.0 file names that no longer exist on the server */
static const char *newName(const char *name) {
    static const char *const map[][2] = {
#ifdef GD19
        { "uploadGJLevel19.php", "uploadGJLevel21.php" }, { "getGJLevels19.php", "getGJLevels21.php" },
        { "downloadGJLevel19.php", "downloadGJLevel22.php" }, { "getGJMapPacks.php", "getGJMapPacks21.php" },
        { "getGJComments19.php", "getGJComments21.php" }, { "uploadGJComment19.php", "uploadGJComment21.php" },
        { "deleteGJComment19.php", "deleteGJComment20.php" }, { "deleteGJLevelUser19.php", "deleteGJLevelUser20.php" },
        { "getGJScores19.php", "getGJScores20.php" }, { "getGJCreators19.php", "getGJScores20.php" },
        { "likeGJItem.php", "likeGJItem211.php" }, { "rateGJStars.php", "rateGJStars211.php" },
        { "updateGJUserScore19.php", "updateGJUserScore22.php" },
#endif
        { "uploadGJLevel20.php", "uploadGJLevel21.php" }, { "getGJLevels20.php", "getGJLevels21.php" },
        { "downloadGJLevel20.php", "downloadGJLevel22.php" }, { "getGJMapPacks20.php", "getGJMapPacks21.php" },
        { "getGJComments20.php", "getGJComments21.php" }, { "uploadGJComment20.php", "uploadGJComment21.php" },
        { "likeGJItem20.php", "likeGJItem211.php" }, { "rateGJStars20.php", "rateGJStars211.php" },
        { "updateGJUserScore20.php", "updateGJUserScore22.php" } };
    u32 i;
    for (i = 0; i < sizeof map / sizeof *map; i++) if (starts(name, map[i][0])) return map[i][1];
    return name;
}
#endif

#ifdef GD19
/* base64 of a gzip file that stores the text as it is. The game's own compressString is no use here: in 1.9 its result
 * can carry leftover memory at the end */
static void putgz(buf *b, const char *s, u32 n) {
    static const u8 head[10] = { 0x1f, 0x8b, 8, 0, 0, 0, 0, 0, 0, 0x0b };
    u8 *g = iat_new(n + n / 0xffff * 5 + 32); u32 o = 0, i, k, left = n, crc = ~0u;
    for (i = 0; i < 10; i++) g[o++] = head[i];
    do {
        u32 m = left > 0xffff ? 0xffff : left;
        left -= m; g[o++] = !left; g[o++] = (u8)m; g[o++] = (u8)(m >> 8); g[o++] = (u8)~m; g[o++] = (u8)(~m >> 8);
        while (m--) { u8 c = (u8)*s++; g[o++] = c; crc ^= c; for (k = 0; k < 8; k++) crc = crc >> 1 ^ (crc & 1 ? 0xedb88320u : 0); }
    } while (left);
    crc = ~crc;
    for (i = 0; i < 4; i++) g[o++] = (u8)(crc >> i * 8);
    for (i = 0; i < 4; i++) g[o++] = (u8)(n >> i * 8);
    putb64(b, g, o); iat_delete(g);
}

/* a 1.9 body in the form 2.0 has after its common parameters. 1.9 has no common parameters: the account fields and
 * versions are somewhere inside. It sends descriptions and comments as plain text */
static void to20(buf *b, const char *old, const char *name, const char *p) {
    int comment = starts(name, "uploadGJComment21.php") || starts(name, "deleteGJComment20.php"), any = 0;
    const char *all = p;
    while (*p) {
        const char *e = fieldEnd(p), *v = p; int drop;
        while (v < e && *v != '=') v++;
        if (v < e) v++;
        drop = starts(p, "udid=") || starts(p, "accountID=") || starts(p, "binaryVersion=")
            || (starts(p, "gameVersion=") && !starts(name, "downloadGJLevel22.php")) || (comment && starts(p, "levelID="));
        if (!drop) {
            if (any) put(b, "&");
            any = 1;
            if (starts(p, "levelDesc=") || starts(p, "comment=")) { putn(b, p, (u32)(v - p)); putb64(b, (const u8 *)v, (u32)(e - v)); }
            else if (starts(p, "levelReplay=")) {          /* plain in 1.9, compressed since 2.0 */
                put(b, "levelInfo=");
                if (v == e || starts(v, "H4s")) putn(b, v, (u32)(e - v));
                else putgz(b, v, (u32)(e - v));
            }
            else if (starts(p, "rating=")) { put(b, "stars="); putn(b, v, (u32)(e - v)); }
            else if (starts(old, "getGJCreators19.php") && starts(p, "type=")) put(b, "type=creators");
            else putn(b, p, (u32)(e - p));
            if (starts(p, "objects=")) put(b, "&coins=0&requestedStars=0");
        }
        p = *e ? e + 1 : e;
    }
    if (comment) { put(b, "&levelID="); putField(b, all, "&levelID="); }
    if (starts(name, "updateGJUserScore22.php")) put(b, "&userCoins=0");
    b->p[b->n] = 0;
}

/* ---- replies: 1.9 shows text as it comes ---- */
/* base64 to text 1.9 can show: its text code breaks on '<' and on bytes above 0x7f, and the separators must not appear */
static u32 plain(char *d, const char *s, u32 n, const char *from, const char *to) {
    u32 i, j, o = 0; n = unb64((u8 *)d, s, n);
    for (i = 0; i < n; i++) {
        u8 c = (u8)d[i];
        if (c >= 0x80 && c < 0xc0) continue;              /* rest of a UTF-8 character */
        if (c >= 0xc0) c = '?'; else if (c < 32 || c == 127) c = ' '; else if (c == '<') c = '(';
        for (j = 0; from[j]; j++) if (c == from[j]) c = (u8)to[j];
        d[o++] = (char)c;
    }
    return o;
}
/* level records key:value:..|key:value:..[#rest]; everything only gets shorter, so it is done in place */
static void plainLevels(str *s, char bar) {              /* bar: '|' between records, or ':' when there is only one */
    char *t = STR(s), *w = t; const char *p = t; int key = 1, desc = 0, pass = 0;
    while (*p && *p != '#') {
        const char *e = p; u32 n, i;
        while (*e && *e != ':' && *e != bar && *e != '#') e++;
        n = (u32)(e - p);
        if (key) { desc = n == 1 && *p == '3'; pass = n == 2 && p[0] == '2' && p[1] == '7'; }
        if (!key && desc) w += plain(w, p, n, ":|#", " / ");
        else if (!key && pass && n > 1) {
            u32 m = unb64((u8 *)w, p, n), ok = m > 0;
            for (i = 0; i < m; i++) { w[i] ^= "26364"[i % 5]; if (w[i] < '0' || w[i] > '9') ok = 0; }
            if (ok) w += m; else *w++ = '0';
        } else for (i = 0; i < n; i++) *w++ = p[i];
        key = *e == ':' ? !key : 1;
        if (*e == ':' || *e == bar) *w++ = *e++;
        p = e;
    }
    while (*p) *w++ = *p++;
    *w = 0; s->len = (u32)(w - t);
}

/* ---- cloud saves: since 2.0 the save text has one-letter tags, which 1.9 does not know (it then crashes) ---- */
static u32 emit(char *d, u32 n, const char *s, u32 len) { u32 i; if (d) for (i = 0; i < len; i++) d[n + i] = s[i]; return n + len; }
/* writes the text with long tags to d, or only counts when d is 0 */
static u32 longTags(char *d, const char *p) {
    static const char *const tag[] = { "kkey", "ddict", "sstring", "iinteger", "rreal", "ttrue" };
    u32 n = 0, i;
    while (*p) {
        const char *q = p; int close;
        while (*q && *q != '<') q++;
        n = emit(d, n, p, (u32)(q - p)); p = q;
        if (!*p) break;
        if (starts(p, "<k>k3</k><s>")) {                  /* level description, base64 since 2.0 */
            const char *e = p += 12; char *t;
            while (*e && *e != '<') e++;
            n = emit(d, n, "<key>k3</key><string>", 21);
            t = iat_new((u32)(e - p) + 4); i = plain(t, p, (u32)(e - p), ":|#&", " / +"); n = emit(d, n, t, i); iat_delete(t);
            p = e; continue;
        }
        close = p[1] == '/'; q = p + 1 + close;
        for (i = 0; i < 6; i++) if (*q == tag[i][0] && (q[1] == '>' || q[1] == ' ' || q[1] == '/')) break;
        n = emit(d, n, p, (u32)(q - p));
        if (i < 6) { n = emit(d, n, tag[i] + 1, slen(tag[i] + 1)); q++; }
        p = q;
    }
    return n;
}
/* replaces ZipUtils::decompressString at 4194d9, which unpacks one part of the save */
static str *hookSaveText(str *text, str packed, int flag) {
    iat_decompress(text, packed, flag);
    if (find(STR(text), " gjver=")) {
        u32 n = longTags(0, STR(text)); char *d = iat_new(n + 16);
        longTags(d, STR(text)); d[n] = 0;
        if (text->cap >= 16) iat_delete(text->u.p);
        text->u.p = d; text->len = n; text->cap = n < 16 ? 16 : n;
    }
    return text;
}
#endif

/* "tail" is the body after the common parameters, without a leading '&' */
static void rewriteTail(buf *b, const char *name, const char *t) {
    const char *q;
    if (starts(name, "uploadGJLevel21.php")) {
        /* 2.1 unlisted=1 is 2.2 unlisted=2 (1 means friends only there) */
        if ((q = copyTo(b, t, "&unlisted="))) { put(b, q[10] == '1' ? "&unlisted=2" : "&unlisted=0"); t = fieldEnd(q + 1); }
        if ((q = find(t, "&ldm="))) {
            q = fieldEnd(q + 1); putn(b, t, (u32)(q - t)); t = q;
            put(b, "&ts=0&notify=0&ct="); putu(b, unixTime());
            put(b, "&bs=1,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0");
        }
        if ((q = copyTo(b, t, "&levelInfo="))) { put(b, "&lrs="); t = q + 11; }
    } else if (starts(name, "downloadGJLevel22.php")) {
        if ((q = copyTo(b, t, "&extras="))) t = fieldEnd(q + 1);
        if ((q = copyTo(b, t, "&gameVersion="))) { put(b, "&gameVersion=22"); t = fieldEnd(q + 1); }
    } else if (starts(name, "updateGJUserScore22.php")) {
        /* only reached when not logged in */
        t = insertBefore(b, t, "&demons=", "&moons=0"); t = insertBefore(b, t, "&iconType=", "&color3=0");
        if ((q = copyTo(b, t, "&gameVersion="))) { put(b, "&gameVersion=22"); t = fieldEnd(q + 1); }
        t = insertBefore(b, t, "&seed=", "&accSwing=1&accJetpack=1");
    } else if (starts(name, "getGJLevels21.php")) {
        if ((q = copyTo(b, t, "&epic=0"))) t = q + 7;
    } else if (starts(name, "getGJDailyLevel.php")) {
        if ((q = copyTo(b, t, "&weekly="))) {
            static const char k[] = "59182"; buf n; char tmp[24]; u32 i;
            put(b, "&type="); t = fieldEnd(q + 1); putn(b, q + 8, (u32)(t - q - 8)); put(b, "&chk=");
            for (i = 0; i < 5; i++) b->p[b->n++] = B64[rnd() % 62];
            n.p = tmp; n.n = 0; putu(&n, rnd() % 1000000);
            for (i = 0; i < n.n; i++) tmp[i] ^= k[i % 5];
            putb64(b, (u8 *)tmp, n.n);
        }
    } else if (starts(name, "getGJScores20.php")) t = insertBefore(b, t, "&secret=", "&stat=0");
    else if (starts(name, "getGJUserInfo20.php")) t = insertBefore(b, t, "&secret=", "&notifMask=65535");
    else if (starts(name, "getGJChallenges.php")) t = insertBefore(b, t, "&secret=", "&gdl=0");
    else if (starts(name, "suggestGJStars20.php")) t = insertBefore(b, t, "&secret=", "&coin=0&demonDiff=0");
    else if (starts(name, "getGJLevelScores211.php")) {
        t = insertBefore(b, t, "&secret=", "&time=0&points=0&plat=0");
        t = insertBefore(b, t, "&s1=", "&mode=0");
        if ((q = copyTo(b, t, "&chk="))) {
            put(b, "&s11=0&s12=0&s13="); puti(b, (int)rnd());
            put(b, "&s14=0&s15=0&s16=&s17=&s18=0&s19=0&s20=");
            puti(b, scoreLevel ? *(int *)(scoreLevel + 0x208) : 1); t = q;
        }
    }
    put(b, t);
    if (starts(name, "deleteGJAccComment20.php")) { put(b, "&targetAccountID="); puti(b, accountID()); }
}

/* uploadGJMessage20 does not exist in 2.209; a message is the first post of a direct thread (14024a..) */
static void rewriteMessage(buf *b, const char *t) {
    static const char k[] = "14251";
    const char *to = find(t, "toAccountID="), *su = find(t, "&subject="), *bo = find(t, "&body=");
    u8 *plain; u32 n, m, i;
    if (!to || !su || !bo) { put(b, "&"); put(b, t); return; }
    su += 9; bo += 6; to += 12;
    plain = iat_new(slen(t) + 4);
    n = unb64(plain, su, (u32)(fieldEnd(su) - su));       /* 2.209 sends direct messages without a subject */
    if (n) plain[n++] = '\n';
    m = unb64(plain + n, bo, (u32)(fieldEnd(bo) - bo));
    for (i = 0; i < m; i++) plain[n + i] ^= k[i % 5];
    put(b, "&threadID=0&secret=Wmfd2893gb7&isDM=1&toAccountID="); putn(b, to, (u32)(fieldEnd(to) - to));
    put(b, "&subject=&token="); putu(b, unixTime() << 20 | (rnd() & 0xfffff));
    put(b, "&body="); putb64(b, plain, n + m);
    iat_delete(plain);
}

/* replaces the three CCHttpRequest::setRequestData calls; the URL is already set */
static THIS void hookSetRequestData(u8 *req, const char *data, u32 size) {
    const char *url = STR(REQ_URL(req)), *name = url, *p, *q;
    char newUrl[300]; buf b, u; int ours;
#ifdef GD19
    const char *old19; buf n19; n19.p = 0; n19.n = 0;
#endif
    for (p = url; *p; p++) if (*p == '/') name = p + 1;
    ours = starts(url, "http://www.boomlings.com/") || find(url, "/database/accounts/") != 0;
    if (!ours || slen(url) > 200) { iat_setRequestData(req, data, size); return; }

    b.p = iat_new(size * 2 + 4096); b.n = 0; u.p = newUrl; u.n = 0;
    if (starts(url, "http://www.boomlings.com/")) {       /* a save host named by the server stays as it is */
#ifdef GD20
        const char *old = name;
        name = newName(name); put(&u, "https"); putn(&u, url + 4, (u32)(old - url - 4)); put(&u, name);
#else
        put(&u, "https"); put(&u, url + 4);
#endif
    } else put(&u, url);

#ifdef GD19
    for (p = old19 = url; *p; p++) if (*p == '/') old19 = p + 1;
    if (name != old19) { n19.p = iat_new(size * 2 + 4096); to20(&n19, old19, name, data); data = n19.p; }
#endif
    if (starts(name, "loginGJAccount.php")) {
        p = find(data, "&password="); q = findLast(data, "&sID=");
        if (p && q && p + 10 < q) {
            putn(&b, data, (u32)(p - data)); put(&b, "&gjp2=");
            putgjp2(&b, p + 10, (u32)(q - p - 10)); put(&b, q);
        } else put(&b, data);
#ifdef GD20
    } else if (starts(name, "syncGJAccount.php")) {       /* first ask which host has the saves, see accountReply */
        u.n = 0; put(&u, "https://www.boomlings.com/database/getAccountURL.php");
        put(&b, "accountID="); puti(&b, accountID()); put(&b, "&type=2&secret=Wmfd2893gb7");
    } else if (starts(name, "backupGJAccount.php") || starts(name, "rateGJLevel.php")) {   /* the difficulty vote of 1.9 is gone */
        u.n = 0; put(&u, "http://127.0.0.1:1/"); put(&b, "blocked=1");
#endif
    } else if (starts(name, "syncGJAccountNew.php")) {
        putBase(&b); put(&b, "&secret=Wmfv3899gc9");
    } else if (starts(name, "backupGJAccountNew.php") && allowCloudSave && (p = find(data, "&saveData="))) {
        putBase(&b); put(&b, p);
    } else if (starts(name, "backupGJAccountNew.php") || starts(name, "updateGJAccSettings20.php")) {
        /* would replace 2.2 data that 2.1 does not know: goes to a closed local port, the game shows a failure */
        u.n = 0; put(&u, "http://127.0.0.1:1/"); put(&b, "blocked=1");
    } else if (starts(name, "updateGJUserScore22.php") && accountID() > 0) {
        /* 2.1 sends its own save's stats by itself; read the profile instead, see hookResponse */
        u.n = 0; put(&u, "https://www.boomlings.com/database/getGJUserInfo20.php");
        putBase(&b); put(&b, "&targetAccountID="); puti(&b, accountID());
        put(&b, "&notifMask=65535&secret=Wmfd2893gb7");
    } else if (starts(name, "uploadGJMessage20.php")) {
        u.n = 0; put(&u, "https://www.boomlings.com/database/sendGJThreadMessage.php");
        putBase(&b); rewriteMessage(&b, skipBase(data));
    } else if (starts(name, "getGJSongInfo.php")) {
        putBase(&b); put(&b, "&"); put(&b, data);
    } else if (starts(data, "gameVersion=")) {
        putBase(&b); put(&b, "&");
#ifdef GD20
        rewrite20(&b, name, skipBase(data));
#ifdef GD19
    } else if (n19.p) {
        putBase(&b); put(&b, "&"); rewrite20(&b, name, data);
#endif
    } else if (starts(name, "likeGJItem211.php")) {
        putBase(&b); put(&b, "&"); rewrite20(&b, name, data);
#else
        rewriteTail(&b, name, skipBase(data));
#endif
    } else put(&b, data);          /* the same in both versions */

    u.p[u.n] = 0; b.p[b.n] = 0;
    iat_setUrl(req, newUrl);
    iat_setRequestData(req, b.p, b.n);
    iat_delete(b.p);
#ifdef GD19
    if (n19.p) iat_delete(n19.p);
#endif
}

#ifdef GD20
/* value of key in a~b~c~d; the text ends at end */
static u32 tilde(const char *p, const char *end, const char *key, const char **v) {
    u32 k = slen(key);
    while (p < end) {
        const char *a = p, *w;
        while (p < end && *p != '~') p++;
        if (p == end) break;
        w = ++p;
        while (p < end && *p != '~') p++;
        if ((u32)(w - 1 - a) == k && same(a, key, k)) { *v = w; return (u32)(p - w); }
        p++;
    }
    *v = ""; return 0;
}
/* now: comment:user|comment:user#page. 2.0 (4885b0): comments#userID:name:accountID|...#page */
static void splitComments(str *s) {
    const char *t = STR(s), *end = find(t, "#"), *p, *e, *c, *v; buf a, u; u32 n, m; char first = 1;
    if (!end || find(end + 1, "#")) return;
    a.p = iat_new(s->len * 2 + 64); a.n = 0; u.p = iat_new(s->len * 2 + 64); u.n = 0;
    for (p = t; p < end; p = e + 1) {
        for (e = p; e < end && *e != '|'; e++) ;
        for (c = p; c < e && *c != ':'; c++) ;
        if (!first) put(&a, "|");
        first = 0;
#ifdef GD19
        { const char *text; u32 k = tilde(p, c, "2", &text);
          if (k) { putn(&a, p, (u32)(text - p)); a.n += plain(a.p + a.n, text, k, "~|#", "-/ "); putn(&a, text + k, (u32)(c - text - k)); }
          else putn(&a, p, (u32)(c - p)); }
#else
        putn(&a, p, (u32)(c - p));
#endif
        if (c < e && (n = tilde(p, c, "3", &v))) {
            const char *name; m = tilde(c + 1, e, "1", &name);
            if (m) {
                if (u.n) put(&u, "|");
                putn(&u, v, n); put(&u, ":"); putn(&u, name, m); put(&u, ":");
                n = tilde(c + 1, e, "16", &v); if (n) putn(&u, v, n); else put(&u, "0");
            }
        }
    }
    put(&a, "#"); putn(&a, u.p, u.n); put(&a, end); a.p[a.n] = 0;
    iat_delete(u.p);
    if (a.n <= s->cap) { setStr(s, a.p, a.n); iat_delete(a.p); }
    else { if (s->cap >= 16) iat_delete(s->u.p); s->u.p = a.p; s->len = s->cap = a.n; }
}
#endif

/* replaces the three calls that turn a reply into a string */
static FAST str *hookResponse(str *out, u8 *resp) {
    u8 *req; const char *url, *q, *p; char *s;
    responseString(out, resp);
    if (!resp || !(req = RESP_REQ(resp))) return out;
    s = STR(out); url = STR(REQ_URL(req));
    if (!find(url, "boomlings.com/") && !find(url, "/database/accounts/")) return out;
    /* 2.209 (14006d270) removes a leading ##P##...##P## popup block; 2.1 has no such step */
    if (out->len >= 10 && starts(s, "##P##") && (q = find(s + 5, "##P##"))) { q += 5; setStr(out, q, out->len - (u32)(q - s)); }
    /* most handlers take any text but -1 as success */
    if (starts(s, "File not found") || s[0] == '<') setStr(out, "-1", 2);
#ifdef GD20
    if (find(url, "/getAccountURL.php")) setStr(out, "-1", 2);      /* only failures get here, see accountReply */
#ifdef GD19
    else if (find(url, "/syncGJAccountNew.php")) {        /* 1.9 would crash on anything that is not a save */
        q = find(s, ";");
        if (!same(s, "-2", 3) && !(starts(s, "H4s") && q && starts(q + 1, "H4s"))) setStr(out, "-1", 2);
    }
#endif
    else if (find(url, "/downloadGJLevel22.php")) {
        if ((q = find(s, "#"))) setStr(out, s, (u32)(q - s));
#ifdef GD19
        if (s[0] != '-') plainLevels(out, ':');
#endif
    }
#ifdef GD19
    else if (find(url, "/getGJLevels21.php")) { if (s[0] != '-') plainLevels(out, '|'); }
#endif
    else if (find(url, "/updateGJUserScore22.php")) { if (toInt(s) <= 0 && !same(s, "-9", 3)) setStr(out, "-1", 2); }
    else if (find(url, "/getGJComments21.php")) splitComments(out);
    else if (find(url, "/uploadGJComment21.php") || find(url, "/uploadGJAccComment20.php")) { if (find(s, "temp")) setStr(out, "-10", 3); }
    else if (find(url, "/restoreGJItems.php")) { if (!find(s, ":")) setStr(out, "-1", 2); }
    else
#endif
    if (find(url, "/uploadGJLevel21.php")) { if (toInt(s) <= 0) setStr(out, "-1", 2); }
    else if (find(url, "/sendGJThreadMessage.php")) { if (!find(s, ":")) setStr(out, "-1", 2); }
    else if (find(url, "/backupGJAccountNew.php")) { if (toInt(s) < 0 && !same(s, "-2", 3)) setStr(out, "-1", 2); }
    else if (REQ_TYPE(req) == TYPE_USERSCORE && find(url, "/getGJUserInfo20.php")) {
        int id = 0, key = 1, two = 0;
        for (p = s; *p; p++) {               /* key:value:key:value */
            if (key) two = p[0] == '2' && p[1] == ':'; else if (two) { id = toInt(p); break; }
            while (*p && *p != ':') p++;
            if (!*p) break;
            key = !key;
        }
        if (id <= 0 && RESP_OK(resp)) id = userID();     /* answered, but no profile yet */
        if (id > 0) { char t[16]; buf b; b.p = t; b.n = 0; puti(&b, id); setStr(out, t, b.n); } else setStr(out, "-1", 2);
    }
    return out;
}

#ifdef GD20
static void mkstr(str *s, const char *t) {
    u32 n = slen(t);
    s->cap = n < 16 ? 15 : n; if (n >= 16) s->u.p = iat_new(n + 1);
    setStr(s, t, n);
}
/* 2.0 (4b7d1d) registers this instead of 4b7e10. The reply to getAccountURL names the host for the real request;
 * 2.1 and later make both requests themselves. */
static THIS void accountReply(void *mgr, void *client, u8 *resp) {
    u8 *req = resp ? RESP_REQ(resp) : 0;
    if (req && REQ_TYPE(req) == TYPE_SYNC && find(STR(REQ_URL(req)), "/getAccountURL.php")) {
        str s; const char *t; char url[256]; int ok;
        responseString(&s, resp); t = STR(&s);
        ok = (starts(t, "http://") || starts(t, "https://")) && s.len < 150 && !find(t, "<") && !find(t, " ");
        if (ok) { buf u; u.p = url; u.n = 0; put(&u, t); put(&u, "/database/accounts/syncGJAccountNew.php"); url[u.n] = 0; }
        if (s.cap >= 16) iat_delete(s.u.p);
        if (ok) {
            str a, b, c;                                  /* the sender frees them */
            mkstr(&a, url); mkstr(&b, "sync=1"); mkstr(&c, "SyncAccount");
            sendAccount(mgr, a, b, c, TYPE_SYNC);
            return;
        }
    }
    accountCallback(mgr, client, resp);
}
/* the like dialog for a comment: the server now wants to know its level */
#ifdef GD19
__attribute__((naked)) static void hookLikeLayer(void) {  /* 1.9 434e55, only for comments; ebx is the cell */
    __asm__("movl 0x180(%ebx), %eax\n\tmovl 0x128(%eax), %eax\n\tmovl %eax, _likeLevel\n\tjmp _likeLayer");
}
#else
__attribute__((naked)) static void hookLikeLayer(void) {  /* 2.0 44cd4c; esi is the GJComment */
    __asm__("cmpl $2, %ecx\n\tjne 1f\n\tmovl 0x128(%esi), %eax\n\tmovl %eax, _likeLevel\n1:\tjmp _likeLayer");
}
#endif
#define EXTRA_HOOK hookLikeLayer
#define REPLY_FUNCTION (void *)accountReply
#else
/* 2.209 also sends the level's version with a score; the caller's level is its first argument */
__attribute__((naked)) static void hookScoreSend(void) {
    __asm__("movl 8(%ebp), %eax\n\tmovl %eax, _scoreLevel\n\tjmp " SEND_REQUEST);
}

#define EXTRA_HOOK hookScoreSend
#define REPLY_FUNCTION 0
#endif

#ifndef MOD     /* read by patch.py */
__attribute__((section(".rdata$hooks"), used)) void *const hooks[] = {
    (void *)hookSetRequestData, (void *)hookResponse, (void *)EXTRA_HOOK, (void *)&allowCloudSave, REPLY_FUNCTION,
#ifdef GD19
    (void *)hookSaveText,
#endif
};
#endif
