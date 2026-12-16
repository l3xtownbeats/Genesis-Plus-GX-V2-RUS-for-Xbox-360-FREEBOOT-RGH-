#include <assert.h>
#include <stdio.h>
#include <string.h>

#include "core/core_options.h"

static void test_parse_and_defaults(void)
{
    gx_core_options options;
    const gx_core_option *region;
    const char *value = NULL;

    gx_core_options_reset(&options);
    assert(gx_core_options_add(&options, "genesis_plus_gx_region_detect",
                               "System Region; auto|ntsc-u|pal|ntsc-j"));
    assert(gx_core_options_add(&options, "genesis_plus_gx_ym2612",
                               "Mega Drive FM; mame (ym2612)|mame (asic ym3438)"));
    assert(gx_core_options_count(&options) == 2U);

    region = gx_core_options_get(&options, 0U);
    assert(region != NULL);
    assert(strcmp(region->description, "System Region") == 0);
    assert(region->value_count == 4U);
    assert(region->selected_index == 0U);
    assert(strcmp(region->values[0], "auto") == 0);
    assert(strcmp(region->values[3], "ntsc-j") == 0);
    assert(gx_core_options_get_value(&options, "genesis_plus_gx_region_detect",
                                     &value));
    assert(strcmp(value, "auto") == 0);
    assert(gx_core_options_get(&options, 2U) == NULL);
}

static void test_change_validation_and_update_latch(void)
{
    gx_core_options options;
    const char *value = NULL;

    gx_core_options_reset(&options);
    assert(gx_core_options_add(&options, "region",
                               "Region; auto|ntsc-u|pal|ntsc-j"));
    assert(gx_core_options_add(&options, "fm",
                               "FM; mame (ym2612)|mame (asic ym3438)"));
    assert(gx_core_options_revision(&options) > 0U);
    assert(!gx_core_options_take_update(&options));

    assert(gx_core_options_select(&options, 0U, 3U));
    assert(gx_core_options_take_update(&options));
    assert(!gx_core_options_take_update(&options));
    assert(gx_core_options_get_value(&options, "region", &value));
    assert(strcmp(value, "ntsc-j") == 0);

    assert(!gx_core_options_select(&options, 0U, 99U));
    assert(!gx_core_options_set_value(&options, "region", "SECAM"));
    assert(gx_core_options_set_value(&options, "fm", "mame (asic ym3438)"));
    assert(gx_core_options_get_value(&options, "fm", &value));
    assert(strcmp(value, "mame (asic ym3438)") == 0);
}

static void test_malformed_and_duplicate_definitions(void)
{
    gx_core_options options;

    gx_core_options_reset(&options);
    assert(!gx_core_options_add(&options, "bad", "No delimiter"));
    assert(!gx_core_options_add(&options, "empty", "Empty; ||"));
    assert(gx_core_options_add(&options, "region", "Region; auto|pal"));
    assert(gx_core_options_add(&options, "region", "Region; ntsc-u|ntsc-j"));
    assert(gx_core_options_count(&options) == 1U);
    assert(strcmp(gx_core_options_get(&options, 0U)->values[0], "auto") == 0);
}

int main(void)
{
    test_parse_and_defaults();
    test_change_validation_and_update_latch();
    test_malformed_and_duplicate_definitions();
    puts("PASS: core option parsing, validation and update tests");
    return 0;
}
