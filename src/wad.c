#include "wad.h"
#include <stdlib.h>
#include <string.h>
#include <stdio.h>

/* ── Little-endian 32-bit read helpers ─────────────────────────────────────── */

static uint32_t read_u32le(const uint8_t *buf)
{
    return (uint32_t)buf[0]
         | ((uint32_t)buf[1] << 8)
         | ((uint32_t)buf[2] << 16)
         | ((uint32_t)buf[3] << 24);
}

/* ── Public API ─────────────────────────────────────────────────────────────── */

Wad *wad_open(const char *path)
{
    FILE *fp = fopen(path, "rb");
    if (!fp) {
        fprintf(stderr, "wad_open: cannot open '%s'\n", path);
        return NULL;
    }

    /* ── Read 12-byte header ─────────────────────────────────────────────── */
    uint8_t hdr[12];
    if (fread(hdr, 1, 12, fp) != 12) {
        fprintf(stderr, "wad_open: short header read in '%s'\n", path);
        fclose(fp);
        return NULL;
    }

    /* Validate magic — DOOM uses IWAD; patch WADs use PWAD.  Both are fine. */
    if (memcmp(hdr, "IWAD", 4) != 0 && memcmp(hdr, "PWAD", 4) != 0) {
        fprintf(stderr, "wad_open: '%s' is not a valid WAD (bad magic)\n", path);
        fclose(fp);
        return NULL;
    }

    uint32_t numlumps   = read_u32le(hdr + 4);
    uint32_t dir_offset = read_u32le(hdr + 8);

    if (numlumps == 0) {
        fprintf(stderr, "wad_open: '%s' has no lumps\n", path);
        fclose(fp);
        return NULL;
    }

    /* ── Read lump directory ─────────────────────────────────────────────── */
    if (fseek(fp, (long)dir_offset, SEEK_SET) != 0) {
        fprintf(stderr, "wad_open: cannot seek to directory in '%s'\n", path);
        fclose(fp);
        return NULL;
    }

    WadLump *lumps = (WadLump *)malloc(numlumps * sizeof(WadLump));
    if (!lumps) {
        fprintf(stderr, "wad_open: out of memory\n");
        fclose(fp);
        return NULL;
    }

    /* Each directory entry is 16 bytes: filepos(4), size(4), name(8) */
    uint8_t entry[16];
    for (uint32_t i = 0; i < numlumps; i++) {
        if (fread(entry, 1, 16, fp) != 16) {
            fprintf(stderr, "wad_open: short directory read at entry %u\n", i);
            free(lumps);
            fclose(fp);
            return NULL;
        }
        lumps[i].filepos = read_u32le(entry + 0);
        lumps[i].size    = read_u32le(entry + 4);
        memcpy(lumps[i].name, entry + 8, 8);
    }

    Wad *w = (Wad *)malloc(sizeof(Wad));
    w->fp       = fp;
    w->numlumps = (int)numlumps;
    w->lumps    = lumps;

    fprintf(stderr, "wad_open: loaded '%s' — %d lumps\n", path, w->numlumps);
    return w;
}

void wad_close(Wad *w)
{
    if (!w) return;
    fclose(w->fp);
    free(w->lumps);
    free(w);
}

int wad_find_lump(const Wad *w, const char *name)
{
    return wad_find_lump_after(w, name, -1);
}

int wad_find_lump_after(const Wad *w, const char *name, int after_idx)
{
    for (int i = after_idx + 1; i < w->numlumps; i++) {
        if (strncmp(w->lumps[i].name, name, 8) == 0)
            return i;
    }
    return -1;
}

void *wad_read_lump(const Wad *w, int idx, int *out_size)
{
    if (idx < 0 || idx >= w->numlumps) return NULL;

    uint32_t size = w->lumps[idx].size;
    if (size == 0) return NULL;

    if (fseek(w->fp, (long)w->lumps[idx].filepos, SEEK_SET) != 0) {
        fprintf(stderr, "wad_read_lump: seek error for lump %d\n", idx);
        return NULL;
    }

    void *buf = malloc(size);
    if (!buf) {
        fprintf(stderr, "wad_read_lump: out of memory (%u bytes)\n", size);
        return NULL;
    }

    if (fread(buf, 1, size, w->fp) != size) {
        fprintf(stderr, "wad_read_lump: short read for lump %d\n", idx);
        free(buf);
        return NULL;
    }

    if (out_size) *out_size = (int)size;
    return buf;
}
