#include "res/rom.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "res/crc32.h"

#ifdef OGRE_PLAYER
#if defined(_WIN32)
#include <windows.h>
#include <bcrypt.h>
#elif defined(__APPLE__)
#include <CommonCrypto/CommonDigest.h>
#else
#include <openssl/evp.h>
#endif

// Public identity of the verified, unmodified US image with any copier
// header removed. A provider failure must never fall back to CRC alone.
static int base_sha256_ok(const uint8_t *buf) {
    static const uint8_t expected[32] = {
        0xb7,0x66,0xc2,0x64,0x98,0xd0,0xaf,0xd6,0x3f,0x44,0xae,0xfd,0xef,0x42,0x64,0x2d,
        0x24,0x83,0xb5,0x4f,0x18,0xd2,0xb8,0x1a,0x4f,0x1d,0x67,0xa5,0x7f,0x64,0x10,0x44
    };
    uint8_t digest[32];
#if defined(_WIN32)
    BCRYPT_ALG_HANDLE alg = NULL;
    BCRYPT_HASH_HANDLE hash = NULL;
    if (!BCRYPT_SUCCESS(BCryptOpenAlgorithmProvider(&alg, BCRYPT_SHA256_ALGORITHM, NULL, 0)))
        return 0;
    int ok = BCRYPT_SUCCESS(BCryptCreateHash(alg, &hash, NULL, 0, NULL, 0, 0)) &&
             BCRYPT_SUCCESS(BCryptHashData(hash, (PUCHAR)buf, ROM_SIZE, 0)) &&
             BCRYPT_SUCCESS(BCryptFinishHash(hash, digest, sizeof digest, 0));
    if (hash) BCryptDestroyHash(hash);
    BCryptCloseAlgorithmProvider(alg, 0);
    if (!ok) return 0;
#elif defined(__APPLE__)
    if (!CC_SHA256(buf, ROM_SIZE, digest)) return 0;
#else
    unsigned int written = 0;
    if (EVP_Digest(buf, ROM_SIZE, digest, &written, EVP_sha256(), NULL) != 1 ||
        written != sizeof digest) return 0;
#endif
    return memcmp(expected, digest, sizeof expected) == 0;
}
#endif

int rom_matches_base(const uint8_t *buf, size_t n) {
    if (!buf || n != ROM_SIZE || crc32_buf(buf, n) != ROM_CRC32) return 0;
#ifdef OGRE_PLAYER
    return base_sha256_ok(buf);
#else
    return 1;
#endif
}

RomStatus rom_check(uint8_t *buf, size_t n, size_t *out_size, char *err, size_t errlen) {
    if (n % 0x8000 == 512) {   // copier header
        memmove(buf, buf + 512, n - 512);
        n -= 512;
    }
    *out_size = n;
    if (n != ROM_SIZE) {
        snprintf(err, errlen, "wrong file size: %zu bytes (expected %u). This is not Ogre Battle (USA)", n, ROM_SIZE);
        return ROM_ERR_SIZE;
    }
    if (memcmp(buf + ROM_TITLE_OFFSET, ROM_TITLE, sizeof ROM_TITLE - 1) != 0) {
        snprintf(err, errlen, "internal title is not '%s'. This is not Ogre Battle (USA)", ROM_TITLE);
        return ROM_ERR_TITLE;
    }
    if (!rom_matches_base(buf, n)) {
        uint32_t crc = crc32_buf(buf, n);
        if (crc != ROM_CRC32)
            snprintf(err, errlen, "CRC32 mismatch: %08X (expected %08X). The ROM is modified, damaged, or another revision",
                     crc, ROM_CRC32);
        else
            snprintf(err, errlen, "SHA-256 verification failed. Choose an unmodified US SNES game file.");
        return ROM_ERR_CRC;
    }
    return ROM_OK;
}

RomStatus rom_load(const char *path, uint8_t **out, size_t *size, char *err, size_t errlen) {
    FILE *f = fopen(path, "rb");
    if (!f) { snprintf(err, errlen, "cannot open %s", path); return ROM_ERR_OPEN; }
    long n = fseek(f, 0, SEEK_END) == 0 ? ftell(f) : -1;
    if (n < 0 || fseek(f, 0, SEEK_SET) != 0) {
        fclose(f);
        snprintf(err, errlen, "cannot seek in %s", path);
        return ROM_ERR_READ;
    }
    // Reject every other length before allocating or reading the file.
    if (n != ROM_SIZE && n != ROM_SIZE + 512) {
        fclose(f);
        snprintf(err, errlen, "%s: wrong file size. This is not Ogre Battle (USA)", path);
        return ROM_ERR_SIZE;
    }
    uint8_t *buf = malloc((size_t)n);
    if (!buf) { fclose(f); snprintf(err, errlen, "out of memory"); return ROM_ERR_NOMEM; }
    if (fread(buf, 1, (size_t)n, f) != (size_t)n || fgetc(f) != EOF || ferror(f)) {
        fclose(f); free(buf);
        snprintf(err, errlen, "cannot read %s", path);
        return ROM_ERR_READ;
    }
    fclose(f);
    RomStatus st = rom_check(buf, n, size, err, errlen);
    if (st != ROM_OK) { free(buf); return st; }
    *out = buf;
    return ROM_OK;
}
