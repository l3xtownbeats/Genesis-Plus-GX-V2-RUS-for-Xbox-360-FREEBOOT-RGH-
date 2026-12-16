#ifndef GX_GENESIS_PLUS_GX_HOST_H
#define GX_GENESIS_PLUS_GX_HOST_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include "xsdk/texture.h"
#include "core/core_options.h"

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
void gx_gpgx_set_input_port(unsigned port, uint16_t buttons,
                            uint8_t left_trigger, uint8_t right_trigger);
void gx_gpgx_set_audio_mix(unsigned volume_percent, bool muted);
bool gx_gpgx_set_button_mapping(unsigned port, unsigned retro_button,
                                uint16_t physical_button_mask);
uint16_t gx_gpgx_get_button_mapping(unsigned port, unsigned retro_button);
size_t gx_gpgx_core_option_count(void);
const gx_core_option *gx_gpgx_core_option_at(size_t index);
bool gx_gpgx_core_option_select(size_t option_index, size_t value_index);
bool gx_gpgx_core_option_set(const char *key, const char *value);
uint32_t gx_gpgx_core_options_revision(void);
bool gx_gpgx_is_active(void);
const XsdkTexture *gx_gpgx_video_texture(void);
uint32_t gx_gpgx_video_width(void);
uint32_t gx_gpgx_video_height(void);
float gx_gpgx_video_aspect(void);
float gx_gpgx_frame_rate(void);
typedef struct gx_save_slot_info {
    bool exists;
    bool valid;
    uint64_t saved_at_utc;
    uint32_t payload_bytes;
} gx_save_slot_info;

bool gx_gpgx_save_slot_info(unsigned slot, gx_save_slot_info *info);
bool gx_gpgx_save_sram(void);
bool gx_gpgx_save_state(unsigned slot);
bool gx_gpgx_load_state(unsigned slot);

#ifdef __cplusplus
}
#endif

#endif
