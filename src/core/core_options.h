#ifndef GX_CORE_OPTIONS_H
#define GX_CORE_OPTIONS_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

enum {
    GX_CORE_OPTIONS_MAX = 96,
    GX_CORE_OPTION_VALUES_MAX = 32,
    GX_CORE_OPTION_KEY_MAX = 80,
    GX_CORE_OPTION_TEXT_MAX = 160,
    GX_CORE_OPTION_VALUE_MAX = 80
};

typedef struct gx_core_option {
    char key[GX_CORE_OPTION_KEY_MAX];
    char description[GX_CORE_OPTION_TEXT_MAX];
    char values[GX_CORE_OPTION_VALUES_MAX][GX_CORE_OPTION_VALUE_MAX];
    size_t value_count;
    size_t selected_index;
} gx_core_option;

typedef struct gx_core_options {
    gx_core_option items[GX_CORE_OPTIONS_MAX];
    size_t count;
    uint32_t revision;
    bool updated;
} gx_core_options;

void gx_core_options_reset(gx_core_options *options);
bool gx_core_options_add(gx_core_options *options,
                         const char *key,
                         const char *legacy_definition);
size_t gx_core_options_count(const gx_core_options *options);
const gx_core_option *gx_core_options_get(const gx_core_options *options,
                                           size_t index);
bool gx_core_options_get_value(const gx_core_options *options,
                               const char *key,
                               const char **value);
bool gx_core_options_select(gx_core_options *options,
                            size_t option_index,
                            size_t value_index);
bool gx_core_options_set_value(gx_core_options *options,
                               const char *key,
                               const char *value);
bool gx_core_options_take_update(gx_core_options *options);
uint32_t gx_core_options_revision(const gx_core_options *options);

#ifdef __cplusplus
}
#endif

#endif
