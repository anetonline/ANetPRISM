/* ANetPRISM -- the HD gem sprite sheets (src/gems_data.c, made by
 * tools/make_gems.py): 4 x 4 tiles, one board cell (6 x 2 characters) each.
 * One sheet for each size of SyncTERM character cell: 8x16 (80x25, 80x30,
 * 132x37 ...), 9x16 (VGA 80x25), 8x14 (EGA 80x25, 80x28 ...) and 8x8
 * (80x43, 80x50, 80x60 ...). */
#ifndef APR_GEMS_H
#define APR_GEMS_H

#define GEM_SHEET_COLS 4
#define GEM_NSHEETS 4
enum { GT_PRISM0 = 7, GT_FLASH = 11, GT_FLARE_H, GT_FLARE_V, GT_NOVA, GT_FROST };

typedef struct {
    int cell_w, cell_h, tile_w, tile_h;      /* pixels: the character cell, a tile */
    const char *file;                        /* its name in SyncTERM's cache */
    const unsigned char *ppm; unsigned ppm_size;
    const unsigned char *pbm; unsigned pbm_size;
} GemSheet;
extern const GemSheet GEM_SHEETS[GEM_NSHEETS];

#endif
