#include "installer/install.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "res/fsutil.h"
#include "res/dialogue.h"
#include "res/audio.h"
#include "res/music.h"
#include "res/sfx.h"
#include "res/events.h"
#include "res/gfx.h"
#include "res/stagemap.h"
#include "res/tilemap.h"
#include "res/endrules.h"
#include "res/credits.h"
#include "res/image.h"
#include "res/pack.h"
#include "res/crc32.h"
#include "installer/transaction.h"

int installer_file(const char *path) {
    struct stat st;
#ifdef _WIN32
    return !stat(path, &st) && (st.st_mode & _S_IFMT) == _S_IFREG;
#else
    return !stat(path, &st) && S_ISREG(st.st_mode);
#endif
}

#define STEPS 14

#define EV(ev, text, step) do { if (fn) fn(ud, ev, text, step, STEPS); } while (0)

int install_run(const char *rom_path, const char *dest, InstallEventFn fn, void *ud,
                char *err, size_t errlen, RomStatus *rom_status) {
    uint8_t *rom = NULL;
    size_t rom_size;
    if (rom_status) *rom_status = ROM_OK;

    EV(IEV_READING, rom_path, 0);
    if (!installer_file(rom_path)) {
        if (rom_status) *rom_status = ROM_ERR_OPEN;
        snprintf(err, errlen, "Select a readable SNES game file");
        return -1;
    }
    FILE *f = fopen(rom_path, "rb");
    if (f) {
        fseek(f, 0, SEEK_END);
        long n = ftell(f);
        fclose(f);
        if (n > 0 && n % 0x8000 == 512) EV(IEV_HEADER, rom_path, 0);
    }
    RomStatus st = rom_load(rom_path, &rom, &rom_size, err, errlen);
    if (st != ROM_OK) {
        if (rom_status) *rom_status = st;
        return -1;
    }
    EV(IEV_ROM_OK, NULL, 0);

    Setup setup = {.setup = INVALID_LOCK, .profile = INVALID_LOCK};
    if (setup_begin(&setup, dest, err, errlen)) goto fail;
    EV(IEV_WRITING, setup.base, 0);
    const char *tmp = setup.stage;
    int s = 0;
    EV(IEV_STEP, "Writing program data", ++s);
    if (pack_write(tmp, rom, rom_size, err, errlen) != 0) goto fail;
    EV(IEV_STEP, "Writing dialogue", ++s);
    if (dialogue_write_pack(tmp, rom, rom_size, err, errlen) != 0) goto fail;
    EV(IEV_STEP, "Writing graphics", ++s);
    if (gfx_write_pack(tmp, rom, rom_size, err, errlen) != 0) goto fail;
    EV(IEV_STEP, "Writing tilemaps", ++s);
    if (tilemap_write_pack(tmp, rom, rom_size, err, errlen) != 0) goto fail;
    EV(IEV_STEP, "Writing stage maps", ++s);
    if (stagemap_write_pack(tmp, rom, rom_size, err, errlen) != 0) goto fail;
    EV(IEV_STEP, "Writing terrain", ++s);
    if (terrain_write_pack(tmp, rom, rom_size, err, errlen) != 0) goto fail;
    EV(IEV_STEP, "Writing audio", ++s);
    if (audio_write_pack(tmp, rom, rom_size, err, errlen) != 0) goto fail;
    EV(IEV_STEP, "Writing music", ++s);
    if (music_write_pack(tmp, rom, rom_size, err, errlen) != 0) goto fail;
    EV(IEV_STEP, "Writing sound effects", ++s);
    if (sfx_write_pack(tmp, rom, rom_size, err, errlen) != 0) goto fail;
    EV(IEV_STEP, "Writing events", ++s);
    if (events_write_pack(tmp, rom, rom_size, err, errlen) != 0) goto fail;
    EV(IEV_STEP, "Writing endings", ++s);
    if (endrules_write_pack(tmp, err, errlen) != 0) goto fail;
    EV(IEV_STEP, "Writing credits", ++s);
    if (credits_write_pack(tmp, rom, rom_size, err, errlen) != 0) goto fail;
    // Verify: the image rebuilt from the installed pack must equal the ROM exactly.
    EV(IEV_STEP, "Checking the result against your ROM", ++s);
    uint8_t *img;
    size_t img_size;
    if (image_build(tmp, &img, &img_size, err, errlen) != 0) {
        char m[512];
        snprintf(m, sizeof m, "verification failed: %s", err);
        snprintf(err, errlen, "%s", m);
        goto fail;
    }
    if (img_size != rom_size || memcmp(img, rom, rom_size) != 0) {
        snprintf(err, errlen, "verification failed: installed data differs from the ROM");
        free(img);
        goto fail;
    }
    free(img);
    EV(IEV_STEP, "Putting game data in place", ++s);
    if (setup_publish(&setup, err, errlen)) goto fail;
    setup_close(&setup);
    free(rom);
    EV(IEV_DONE, dest, STEPS);
    return 0;

fail:
    setup_close(&setup);
    free(rom);
    return -1;
}

int install_is_current(const char *dest) {
    if (!*dest || strlen(dest)>INSTALL_MAX_DEST) return 0;
    char base[1300], err[512];
    uint8_t *img;
    size_t n;
    snprintf(base, sizeof base, "%s/data/base", dest);
    PackManifest m;
    if (pack_read_manifest(base, &m, err, sizeof err) != 0) return 0;
    int valid = m.image_size == ROM_SIZE && m.source_crc32 == ROM_CRC32;
    pack_manifest_free(&m);
    if (!valid || image_build(base, &img, &n, err, sizeof err) != 0) return 0;
    int ok = rom_matches_base(img,n);
    free(img);
    return ok;
}
