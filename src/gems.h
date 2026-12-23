/* ANetPRISM -- the HD gem sprite sheet (src/gems_data.c, made by
 * tools/make_gems.py): 4 x 4 tiles of 48x32 pixels, one board cell each. */
#ifndef APR_GEMS_H
#define APR_GEMS_H

#define GEM_TW 48
#define GEM_TH 32
#define GEM_SHEET_COLS 4
enum { GT_PRISM0 = 7, GT_FLASH = 11, GT_FLARE_H, GT_FLARE_V, GT_NOVA, GT_FROST };

extern const char GEMS_FILE[];
extern const unsigned GEMS_PPM_SIZE, GEMS_PBM_SIZE;
extern const unsigned char GEMS_PPM[], GEMS_PBM[];

#endif
