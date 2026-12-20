/*

checkcore.h - CRC32 / MD5 / SHA-1 / SHA-256 for the Checksum tool (Directory Opus 4.20 extras).
Streaming, endian neutral (plain byte arithmetic, works on 68k and on the host test).  Uses the I/O layer of ../Split/splitcore.h.

Output lines are "HEX  name" (md5sum / sha1sum / sha256sum format); CHECK reads such files.

*/

#ifndef CHECKCORE_H
#define CHECKCORE_H

#include "../Split/splitcore.h"

enum { HA_CRC32 = 0, HA_MD5 = 1, HA_SHA1 = 2, HA_SHA256 = 3 };

typedef struct {
    u32 s[8];
    u64 len;
    unsigned char buf[64];
    int fill, algo;
} HashCtx;

#define ROL(x, n) (((x) << (n)) | ((x) >> (32 - (n))))
#define ROR(x, n) (((x) >> (n)) | ((x) << (32 - (n))))

static const u32 md5_k[64] = { 0xd76aa478, 0xe8c7b756, 0x242070db, 0xc1bdceee, 0xf57c0faf, 0x4787c62a, 0xa8304613,
                               0xfd469501, 0x698098d8, 0x8b44f7af, 0xffff5bb1, 0x895cd7be, 0x6b901122, 0xfd987193,
                               0xa679438e, 0x49b40821, 0xf61e2562, 0xc040b340, 0x265e5a51, 0xe9b6c7aa, 0xd62f105d,
                               0x02441453, 0xd8a1e681, 0xe7d3fbc8, 0x21e1cde6, 0xc33707d6, 0xf4d50d87, 0x455a14ed,
                               0xa9e3e905, 0xfcefa3f8, 0x676f02d9, 0x8d2a4c8a, 0xfffa3942, 0x8771f681, 0x6d9d6122,
                               0xfde5380c, 0xa4beea44, 0x4bdecfa9, 0xf6bb4b60, 0xbebfbc70, 0x289b7ec6, 0xeaa127fa,
                               0xd4ef3085, 0x04881d05, 0xd9d4d039, 0xe6db99e5, 0x1fa27cf8, 0xc4ac5665, 0xf4292244,
                               0x432aff97, 0xab9423a7, 0xfc93a039, 0x655b59c3, 0x8f0ccc92, 0xffeff47d, 0x85845dd1,
                               0x6fa87e4f, 0xfe2ce6e0, 0xa3014314, 0x4e0811a1, 0xf7537e82, 0xbd3af235, 0x2ad7d2bb,
                               0xeb86d391 };
static const unsigned char md5_r[64] = { 7, 12, 17, 22, 7, 12, 17, 22, 7, 12, 17, 22, 7, 12, 17, 22,
                                         5, 9,  14, 20, 5, 9,  14, 20, 5, 9,  14, 20, 5, 9,  14, 20,
                                         4, 11, 16, 23, 4, 11, 16, 23, 4, 11, 16, 23, 4, 11, 16, 23,
                                         6, 10, 15, 21, 6, 10, 15, 21, 6, 10, 15, 21, 6, 10, 15, 21 };
static const u32 sha256_k[64] = { 0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b, 0x59f111f1, 0x923f82a4,
                                  0xab1c5ed5, 0xd807aa98, 0x12835b01, 0x243185be, 0x550c7dc3, 0x72be5d74, 0x80deb1fe,
                                  0x9bdc06a7, 0xc19bf174, 0xe49b69c1, 0xefbe4786, 0x0fc19dc6, 0x240ca1cc, 0x2de92c6f,
                                  0x4a7484aa, 0x5cb0a9dc, 0x76f988da, 0x983e5152, 0xa831c66d, 0xb00327c8, 0xbf597fc7,
                                  0xc6e00bf3, 0xd5a79147, 0x06ca6351, 0x14292967, 0x27b70a85, 0x2e1b2138, 0x4d2c6dfc,
                                  0x53380d13, 0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85, 0xa2bfe8a1, 0xa81a664b,
                                  0xc24b8b70, 0xc76c51a3, 0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070, 0x19a4c116,
                                  0x1e376c08, 0x2748774c, 0x34b0bcb5, 0x391c0cb3, 0x4ed8aa4a, 0x5b9cca4f, 0x682e6ff3,
                                  0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208, 0x90befffa, 0xa4506ceb, 0xbef9a3f7,
                                  0xc67178f2 };

/* Start a new hash computation for ALGO (set the algorithm's initial state values). */
static void hash_init(HashCtx *c, int algo)
{
    memset(c, 0, sizeof *c);
    c->algo = algo;
    switch (algo) {
        case HA_CRC32: sc_crcmake(); break;
        case HA_MD5:
            c->s[0] = 0x67452301;
            c->s[1] = 0xefcdab89;
            c->s[2] = 0x98badcfe;
            c->s[3] = 0x10325476;
            break;
        case HA_SHA1:
            c->s[0] = 0x67452301;
            c->s[1] = 0xefcdab89;
            c->s[2] = 0x98badcfe;
            c->s[3] = 0x10325476;
            c->s[4] = 0xc3d2e1f0;
            break;
        case HA_SHA256:
            c->s[0] = 0x6a09e667;
            c->s[1] = 0xbb67ae85;
            c->s[2] = 0x3c6ef372;
            c->s[3] = 0xa54ff53a;
            c->s[4] = 0x510e527f;
            c->s[5] = 0x9b05688c;
            c->s[6] = 0x1f83d9ab;
            c->s[7] = 0x5be0cd19;
            break;
    }
}

/*
 * MD5 compression of one 64-byte block (RFC 1321). MD5 is little-endian - on the big-endian 68k the words must
 * be assembled byte by byte.
 */
static void md5_block(HashCtx *c, const unsigned char *p)
{
    u32 w[16], a = c->s[0], b = c->s[1], cc = c->s[2], d = c->s[3], f, t;
    int i, g;
    for (i = 0; i < 16; i++)
        w[i] = (u32)p[i * 4] | ((u32)p[i * 4 + 1] << 8) | ((u32)p[i * 4 + 2] << 16) | ((u32)p[i * 4 + 3] << 24);
    for (i = 0; i < 64; i++) {
        if (i < 16) {
            f = (b & cc) | (~b & d);
            g = i;
        }
        else if (i < 32) {
            f = (d & b) | (~d & cc);
            g = (5 * i + 1) & 15;
        }
        else if (i < 48) {
            f = b ^ cc ^ d;
            g = (3 * i + 5) & 15;
        }
        else {
            f = cc ^ (b | ~d);
            g = (7 * i) & 15;
        }
        t = d;
        d = cc;
        cc = b;
        b = b + ROL(a + f + md5_k[i] + w[g], md5_r[i]);
        a = t;
    }
    c->s[0] += a;
    c->s[1] += b;
    c->s[2] += cc;
    c->s[3] += d;
}

/* SHA-1 compression of one 64-byte block (FIPS 180): 80 rounds over a 16-word message expanded to 80 words. */
static void sha1_block(HashCtx *c, const unsigned char *p)
{
    u32 w[80], a = c->s[0], b = c->s[1], cc = c->s[2], d = c->s[3], e = c->s[4], f, k, t;
    int i;
    for (i = 0; i < 16; i++)
        w[i] = ((u32)p[i * 4] << 24) | ((u32)p[i * 4 + 1] << 16) | ((u32)p[i * 4 + 2] << 8) | (u32)p[i * 4 + 3];
    for (i = 16; i < 80; i++) w[i] = ROL(w[i - 3] ^ w[i - 8] ^ w[i - 14] ^ w[i - 16], 1);
    for (i = 0; i < 80; i++) {
        if (i < 20) {
            f = (b & cc) | (~b & d);
            k = 0x5a827999;
        }
        else if (i < 40) {
            f = b ^ cc ^ d;
            k = 0x6ed9eba1;
        }
        else if (i < 60) {
            f = (b & cc) | (b & d) | (cc & d);
            k = 0x8f1bbcdc;
        }
        else {
            f = b ^ cc ^ d;
            k = 0xca62c1d6;
        }
        t = ROL(a, 5) + f + e + k + w[i];
        e = d;
        d = cc;
        cc = ROL(b, 30);
        b = a;
        a = t;
    }
    c->s[0] += a;
    c->s[1] += b;
    c->s[2] += cc;
    c->s[3] += d;
    c->s[4] += e;
}

/* SHA-256 compression of one 64-byte block: 64 rounds with the round constants K[]. */
static void sha256_block(HashCtx *c, const unsigned char *p)
{
    u32 w[64], v[8], t1, t2;
    int i;
    for (i = 0; i < 16; i++)
        w[i] = ((u32)p[i * 4] << 24) | ((u32)p[i * 4 + 1] << 16) | ((u32)p[i * 4 + 2] << 8) | (u32)p[i * 4 + 3];
    for (i = 16; i < 64; i++) {
        u32 s0 = ROR(w[i - 15], 7) ^ ROR(w[i - 15], 18) ^ (w[i - 15] >> 3),
            s1 = ROR(w[i - 2], 17) ^ ROR(w[i - 2], 19) ^ (w[i - 2] >> 10);
        w[i] = w[i - 16] + s0 + w[i - 7] + s1;
    }
    for (i = 0; i < 8; i++) v[i] = c->s[i];
    for (i = 0; i < 64; i++) {
        t1 = v[7] + (ROR(v[4], 6) ^ ROR(v[4], 11) ^ ROR(v[4], 25)) + ((v[4] & v[5]) ^ (~v[4] & v[6])) + sha256_k[i] +
             w[i];
        t2 = (ROR(v[0], 2) ^ ROR(v[0], 13) ^ ROR(v[0], 22)) + ((v[0] & v[1]) ^ (v[0] & v[2]) ^ (v[1] & v[2]));
        v[7] = v[6];
        v[6] = v[5];
        v[5] = v[4];
        v[4] = v[3] + t1;
        v[3] = v[2];
        v[2] = v[1];
        v[1] = v[0];
        v[0] = t1 + t2;
    }
    for (i = 0; i < 8; i++) c->s[i] += v[i];
}

/* Run the compression function of the selected algorithm (CRC32 needs no blocks). */
static void hash_block(HashCtx *c, const unsigned char *p)
{
    switch (c->algo) {
        case HA_MD5: md5_block(c, p); break;
        case HA_SHA1: sha1_block(c, p); break;
        default: sha256_block(c, p);
    }
}

/* Feed LEN bytes: collect them into 64-byte blocks and compress every full block. */
static void hash_update(HashCtx *c, const unsigned char *p, long n)
{
    if (c->algo == HA_CRC32) {
        c->s[0] = sc_crcupdate(c->s[0], p, n);
        c->len += (u64)n;
        return;
    }
    c->len += (u64)n;
    while (n > 0) {
        if (c->fill == 0 && n >= 64) {
            hash_block(c, p);
            p += 64;
            n -= 64;
            continue;
        }
        {
            int take = 64 - c->fill;
            if (take > n) take = (int)n;
            memcpy(c->buf + c->fill, p, take);
            c->fill += take;
            p += take;
            n -= take;
        }
        if (c->fill == 64) {
            hash_block(c, c->buf);
            c->fill = 0;
        }
    }
}

/* final value as lower-case hex into out (at least 65 bytes); returns the digest length in hex chars */
/* Pad the last block (0x80, zeros, the length in bits) and produce the digest as hex text. */
static int hash_final(HashCtx *c, char *out)
{
    static const char hx[] = "0123456789abcdef";
    int i, j, words = 0, le = 0;
    u64 bits;
    if (c->algo == HA_CRC32) {
        sprintf(out, "%08x", (unsigned)c->s[0]);
        return 8;
    }
    bits = c->len * 8;
    c->buf[c->fill++] = 0x80;
    if (c->fill > 56) {
        while (c->fill < 64) c->buf[c->fill++] = 0;
        hash_block(c, c->buf);
        c->fill = 0;
    }
    while (c->fill < 56) c->buf[c->fill++] = 0;
    le = (c->algo == HA_MD5);
    for (i = 0; i < 8; i++)
        c->buf[56 + i] = le ? (unsigned char)(bits >> (8 * i)) : (unsigned char)(bits >> (8 * (7 - i)));
    hash_block(c, c->buf);
    words = (c->algo == HA_MD5) ? 4 : (c->algo == HA_SHA1) ? 5 : 8;
    for (i = 0; i < words; i++)
        for (j = 0; j < 4; j++) {
            unsigned char b = le ? (unsigned char)(c->s[i] >> (8 * j)) : (unsigned char)(c->s[i] >> (8 * (3 - j)));
            out[(i * 4 + j) * 2] = hx[b >> 4];
            out[(i * 4 + j) * 2 + 1] = hx[b & 15];
        }
    out[words * 8] = 0;
    return words * 8;
}

/* hash a whole file; 0 ok, -1 cannot open, -2 read error.  done/total drive the progress display (total 0 = unknown). */
/* Hash a whole file in big chunks; returns 0 if it could not be read. */
static int hash_file(const char *path, int algo, char *hex, int quiet)
{
    sc_file f;
    HashCtx c;
    unsigned char *buf;
    long buflen, n;
    u64 total = 0, done = 0;
    if (!(f = sc_open_r(path))) return -1;
    if (!(buf = sc_getbuf(&buflen))) {
        sc_close(f);
        return -1;
    }
    sc_size(path, &total);
    hash_init(&c, algo);
    sc_lastshown = 0;
    while ((n = sc_read(f, buf, buflen)) > 0) {
        hash_update(&c, buf, n);
        done += (u64)n;
        sc_progress(quiet, "Reading", done, total);
    }
    sc_close(f);
    free(buf);
    sc_endprogress(quiet);
    if (n < 0) return -2;
    hash_final(&c, hex);
    return 0;
}

/*
 * Guess the algorithm from the length of a hex digest in a list file (8 = CRC32, 32 = MD5, 40 = SHA-1, 64 =
 * SHA-256).
 */
static int hash_algofromlen(int hexlen)
{
    switch (hexlen) {
        case 8: return HA_CRC32;
        case 32: return HA_MD5;
        case 40: return HA_SHA1;
        case 64: return HA_SHA256;
    }
    return -1;
}

#endif
