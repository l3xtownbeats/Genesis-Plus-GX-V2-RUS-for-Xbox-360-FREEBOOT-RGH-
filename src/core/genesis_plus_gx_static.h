#ifndef GX_GENESIS_PLUS_GX_STATIC_H
#define GX_GENESIS_PLUS_GX_STATIC_H

#ifdef __cplusplus
extern "C" {
#endif

/* Returns the linked Genesis Plus GX libretro ABI version.
 * This symbol forces the static archive to participate in the XEX link. */
unsigned gx_genesis_plus_gx_linked_api_version(void);

#ifdef __cplusplus
}
#endif

#endif
