#include "res/pack.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "res/crc32.h"
#include "res/fsutil.h"
#include "res/ini.h"
#include "res/table.h"

#ifdef OGRE_PLAYER
#include "res/rom.h"
#ifdef _WIN32
#include <windows.h>
#else
#include <sys/stat.h>
#endif
// Only consume the layout produced by setup. Reject redirected folders,
// devices and unexpectedly large inputs before entering a text reader.
static int base_entry(const char *dir,const char *leaf,unsigned limit) {
    char p[1200];
    int len=snprintf(p,sizeof p,"%s%s%s",dir,*leaf?"/":"",leaf);
    if(len<=0 || (size_t)len>=sizeof p)return 0;
#ifdef _WIN32
    WIN32_FILE_ATTRIBUTE_DATA d;
    if(!GetFileAttributesExA(p,GetFileExInfoStandard,&d) ||
       (d.dwFileAttributes&(FILE_ATTRIBUTE_REPARSE_POINT|FILE_ATTRIBUTE_DEVICE)))return 0;
    if(!limit)return !!(d.dwFileAttributes&FILE_ATTRIBUTE_DIRECTORY);
    return !(d.dwFileAttributes&FILE_ATTRIBUTE_DIRECTORY) && !d.nFileSizeHigh &&
           d.nFileSizeLow>0 && d.nFileSizeLow<=limit;
#else
    struct stat st;
    if(lstat(p,&st))return 0;
    if(!limit)return S_ISDIR(st.st_mode);
    return S_ISREG(st.st_mode) && st.st_size>0 && st.st_size<=limit;
#endif
}
static int base_layout(const char *dir) {
    char parent[1200];
    int len=snprintf(parent,sizeof parent,"%s",dir);
    if(len<=0 || (size_t)len>=sizeof parent)return 0;
    // The setup writer and the runtime append the final slash themselves.
    char *last=strrchr(parent,'/');
    if(!last)return 0;
    *last=0;
    return base_entry(parent,"",0) && base_entry(dir,"",0) &&
           base_entry(dir,"manifest.ini",65536) &&
           base_entry(dir,"code",0) && base_entry(dir,"tables",0);
}
static int base_table(const char *dir,const char *file,const char *name) {
    int count=0;
    const TableSchema *const *schemas=schemas_all(&count);
    for(int i=0;i<count;i++)if(!strcmp(schemas[i]->name,name)) {
        char expected[192];
        int n=snprintf(expected,sizeof expected,"tables/%s.tsv",schemas[i]->name);
        return n>0 && (size_t)n<sizeof expected && !strcmp(file,expected) &&
            base_entry(dir,file,ROM_SIZE);
    }
    return 0;
}
#endif

static int write_file(const char *path, const void *data, size_t n) {
    FILE *f = fopen(path, "wb");
    if (!f) return -1;
    int ok = fwrite(data, 1, n, f) == n;
    if (fclose(f) != 0) ok = 0;
    return ok ? 0 : -1;
}

int pack_write(const char *dir, const uint8_t *image, size_t size, char *err, size_t errlen) {
    int n;
    const TableSchema *const *all = schemas_all(&n);
    return pack_write_ex(dir, image, size, all, n, err, errlen);
}

int pack_write_ex(const char *dir, const uint8_t *image, size_t size, const TableSchema *const *schemas,
                  int nschemas, char *err, size_t errlen) {
    char path[1200];
    int rc = -1;
    FILE *m = NULL;
    uint8_t *owned = calloc(size ? size : 1, 1);   // 1 = byte belongs to a table
    if (!owned) { snprintf(err, errlen, "out of memory"); return -1; }

    snprintf(path, sizeof path, "%s/code", dir);
    if (fs_mkdir_p(path) != 0) { snprintf(err, errlen, "cannot create %s", path); goto done; }
    snprintf(path, sizeof path, "%s/tables", dir);
    if (fs_mkdir_p(path) != 0) { snprintf(err, errlen, "cannot create %s", path); goto done; }

    snprintf(path, sizeof path, "%s/manifest.ini", dir);
    m = fopen(path, "wb");
    if (!m) { snprintf(err, errlen, "cannot write %s", path); goto done; }
    fprintf(m, "; Resource pack written by ogre-install.\n[pack]\nformat = %d\n"
               "source_crc32 = %08X\nimage_size = %zu\n",
            PACK_FORMAT, crc32_buf(image, size), size);

    for (int si = 0; si < nschemas; si++) {
        const TableSchema *s = schemas[si];
        TableRange r[64];
        int nr = table_ranges(s, r, 64);
        if (nr < 0 || nr > 64) { snprintf(err, errlen, "table %s: too many ranges", s->name); goto done; }
        for (int i = 0; i < nr; i++) {
            if ((uint64_t)r[i].offset + r[i].len > size) {
                snprintf(err, errlen, "table %s: range 0x%X does not fit the image", s->name, r[i].offset);
                goto done;
            }
            for (uint32_t k = 0; k < r[i].len; k++) {
                if (owned[r[i].offset + k]) {
                    snprintf(err, errlen, "table %s: byte 0x%X is owned by two tables or columns", s->name,
                             r[i].offset + k);
                    goto done;
                }
                owned[r[i].offset + k] = 1;
            }
        }
        char *tsv;
        size_t tlen;
        if (table_decode(s, image, size, &tsv, &tlen, err, errlen) != 0) goto done;
        snprintf(path, sizeof path, "%s/tables/%s.tsv", dir, s->name);
        int bad = write_file(path, tsv, tlen);
        free(tsv);
        if (bad) { snprintf(err, errlen, "cannot write %s", path); goto done; }
        fprintf(m, "\n[table]\nfile = tables/%s.tsv\nschema = %s\n", s->name, s->name);
    }

    for (size_t off = 0; off < size; off += PACK_REGION_SIZE) {
        size_t end = size - off < PACK_REGION_SIZE ? size : off + PACK_REGION_SIZE;
        size_t a = off;
        while (a < end) {
            while (a < end && owned[a]) a++;     // skip table bytes
            size_t b = a;
            while (b < end && !owned[b]) b++;    // run of raw bytes
            if (b > a) {
                char rel[64];
                snprintf(rel, sizeof rel, "code/%06zX.bin", a);
                snprintf(path, sizeof path, "%s/%s", dir, rel);
                if (write_file(path, image + a, b - a) != 0) { snprintf(err, errlen, "cannot write %s", path); goto done; }
                fprintf(m, "\n[region]\nfile = %s\noffset = 0x%06zX\n", rel, a);
            }
            a = b;
        }
    }
    if (fclose(m) != 0) { m = NULL; snprintf(err, errlen, "cannot write manifest"); goto done; }
    m = NULL;
    rc = 0;
done:
    if (m) fclose(m);
    free(owned);
    return rc;
}

static int parse_u32(const char *s, uint32_t *out) {
    char *end;
    unsigned long v = strtoul(s, &end, 0);   // base 0: accepts 0x... and decimal
    if (end == s || *end) return -1;
    *out = (uint32_t)v;
    return 0;
}

void pack_manifest_free(PackManifest *m) {
    for (int i = 0; i < m->nregions; i++) free(m->regions[i].file);
    free(m->regions);
    for (int i = 0; i < m->ntables; i++) { free(m->tables[i].file); free(m->tables[i].schema); }
    free(m->tables);
    memset(m, 0, sizeof *m);
}

int pack_read_manifest(const char *dir, PackManifest *m, char *err, size_t errlen) {
    memset(m, 0, sizeof *m);
    char path[1200], perr[256];
    snprintf(path, sizeof path, "%s/manifest.ini", dir);
#ifdef OGRE_PLAYER
    if(!base_layout(dir)) {
        snprintf(err,errlen,"Missing or invalid base folder or manifest. Run setup again in a private folder.");
        return -1;
    }
#endif
    Ini ini;
    if (ini_load(&ini, path, perr, sizeof perr) != 0) { snprintf(err, errlen, "%s", perr); return -1; }

    int have_pack = 0;
    for (int i = 0; i < ini.nsections; i++) {
        IniSection *s = &ini.sections[i];
        if (!strcmp(s->name, "pack")) {
            const char *fmt = ini_get(s, "format"), *crc = ini_get(s, "source_crc32"), *sz = ini_get(s, "image_size");
            uint32_t c;
            if (!fmt || parse_u32(fmt, &m->format) != 0) { snprintf(err, errlen, "manifest: bad [pack] format"); goto fail; }
            if (m->format != PACK_FORMAT) {
                snprintf(err, errlen, "manifest: unsupported pack format %u (this build reads %d)", m->format, PACK_FORMAT);
                goto fail;
            }
            if (!crc || sscanf(crc, "%x", &c) != 1) { snprintf(err, errlen, "manifest: bad [pack] source_crc32"); goto fail; }
            m->source_crc32 = c;
            if (!sz || parse_u32(sz, &m->image_size) != 0 || !m->image_size) { snprintf(err, errlen, "manifest: bad [pack] image_size"); goto fail; }
#ifdef OGRE_PLAYER
            if(have_pack || m->image_size!=ROM_SIZE || m->source_crc32!=ROM_CRC32) {
                snprintf(err,errlen,"Unexpected game data. Use the unmodified US SNES game.");
                goto fail;
            }
#endif
            have_pack = 1;
        } else if (!strcmp(s->name, "region")) {
            const char *file = ini_get(s, "file"), *off = ini_get(s, "offset");
            uint32_t o;
            if (!file || !off || parse_u32(off, &o) != 0) {
                snprintf(err, errlen, "manifest: [region] at line %d needs 'file' and 'offset'", s->line);
                goto fail;
            }
#ifdef OGRE_PLAYER
            char expected[64];
            snprintf(expected,sizeof expected,"code/%06X.bin",o);
            if(o>=ROM_SIZE || strcmp(file,expected) || !base_entry(dir,file,PACK_REGION_SIZE)) {
                snprintf(err,errlen,"Missing or invalid region at manifest line %d",s->line);
                goto fail;
            }
#endif
            PackRegion *r = realloc(m->regions, (m->nregions + 1) * sizeof *r);
            if (!r) { snprintf(err, errlen, "out of memory"); goto fail; }
            m->regions = r;
            r[m->nregions].file = strdup(file);
            r[m->nregions].offset = o;
            m->nregions++;
            if(!r[m->nregions-1].file){snprintf(err,errlen,"out of memory");goto fail;}
        } else if (!strcmp(s->name, "table")) {
            const char *file = ini_get(s, "file"), *schema = ini_get(s, "schema");
            if (!file || !schema) {
                snprintf(err, errlen, "manifest: [table] at line %d needs 'file' and 'schema'", s->line);
                goto fail;
            }
#ifdef OGRE_PLAYER
            if(!base_table(dir,file,schema)) {
                snprintf(err,errlen,"Missing or invalid table at manifest line %d",s->line);
                goto fail;
            }
#endif
            PackTable *t = realloc(m->tables, (m->ntables + 1) * sizeof *t);
            if (!t) { snprintf(err, errlen, "out of memory"); goto fail; }
            m->tables = t;
            t[m->ntables].file = strdup(file);
            t[m->ntables].schema = strdup(schema);
            m->ntables++;
            if(!t[m->ntables-1].file || !t[m->ntables-1].schema){snprintf(err,errlen,"out of memory");goto fail;}
        } else if (*s->name) {
            fprintf(stderr, "pack: warning: ignoring unknown section [%s] (line %d)\n", s->name, s->line);
        }
    }
    if (!have_pack) { snprintf(err, errlen, "manifest: missing [pack] section"); goto fail; }
    ini_free(&ini);
    return 0;
fail:
    ini_free(&ini);
    pack_manifest_free(m);
    return -1;
}
