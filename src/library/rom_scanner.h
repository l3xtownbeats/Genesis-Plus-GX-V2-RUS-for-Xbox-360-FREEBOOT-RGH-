#ifndef GX_ROM_SCANNER_H
#define GX_ROM_SCANNER_H

#include <stdbool.h>
#include <stddef.h>

#include "menu/library_menu.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct gx_rom_library {
    gx_library_game *games;
    size_t game_count;
    size_t capacity;
} gx_rom_library;

/* Scans a directory recursively. CRC32 is computed from each supported file.
 * Metadata is NULL until it is confirmed by a local database. */
bool gx_rom_library_scan(gx_rom_library *library,
                         const char *root,
                         char *error,
                         size_t error_capacity);
void gx_rom_library_destroy(gx_rom_library *library);

#ifdef __cplusplus
}
#endif

#endif
