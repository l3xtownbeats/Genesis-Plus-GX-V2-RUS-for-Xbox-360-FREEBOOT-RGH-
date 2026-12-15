#ifndef GX_GENESIS_PLUS_GX_HOST_H
#define GX_GENESIS_PLUS_GX_HOST_H

#include <stdbool.h>
#include <stdint.h>
#include "xsdk/texture.h"

#ifdef __cplusplus
extern "C" {
#endif

bool gx_gpgx_initialize(void);
void gx_gpgx_shutdown(void);
bool gx_gpgx_load_game(const char *rom_path, const char *crc32);
void gx_gpgx_unload_game(void);
void gx_gpgx_run_frame(void);
void gx_gpgx_reset(void);
void gx_gpgx_set_input(uint16_t buttons, uint8_t left_trigger,
                       uint8_t right_trigger);
bool gx_gpgx_is_active(void);
const XsdkTexture *gx_gpgx_video_texture(void);
uint32_t gx_gpgx_video_width(void);
uint32_t gx_gpgx_video_height(void);
float gx_gpgx_video_aspect(void);
float gx_gpgx_frame_rate(void);
bool gx_gpgx_save_sram(void);
bool gx_gpgx_save_state(unsigned slot);
bool gx_gpgx_load_state(unsigned slot);

#ifdef __cplusplus
}
#endif

#endif
