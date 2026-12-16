#include "core/core_options.h"

#include <ctype.h>
#include <string.h>

static bool gx_copy_trimmed(char *destination, size_t capacity,
                            const char *source, size_t length)
{
    size_t begin = 0U;
    size_t end = length;

    if (destination == NULL || capacity == 0U || source == NULL)
        return false;
    while (begin < end && isspace((unsigned char)source[begin]))
        ++begin;
    while (end > begin && isspace((unsigned char)source[end - 1U]))
        --end;
    if (end == begin || end - begin >= capacity)
        return false;

    memcpy(destination, source + begin, end - begin);
    destination[end - begin] = '\0';
    return true;
}

static void gx_copy_description(char *destination, size_t capacity,
                                const char *source, size_t length)
{
    size_t begin = 0U;
    size_t end = length;
    size_t copy;

    if (destination == NULL || capacity == 0U)
        return;
    destination[0] = '\0';
    if (source == NULL)
        return;

    while (begin < end && isspace((unsigned char)source[begin]))
        ++begin;
    while (end > begin && isspace((unsigned char)source[end - 1U]))
        --end;
    copy = end - begin;
    if (copy >= capacity)
        copy = capacity - 1U;
    if (copy > 0U)
        memcpy(destination, source + begin, copy);
    destination[copy] = '\0';
}

void gx_core_options_reset(gx_core_options *options)
{
    if (options != NULL)
        memset(options, 0, sizeof(*options));
}

bool gx_core_options_add(gx_core_options *options,
                         const char *key,
                         const char *legacy_definition)
{
    gx_core_option item;
    const char *separator;
    const char *cursor;
    size_t i;

    if (options == NULL || key == NULL || key[0] == '\0' ||
        legacy_definition == NULL || options->count >= GX_CORE_OPTIONS_MAX)
        return false;

    for (i = 0U; i < options->count; ++i) {
        if (strcmp(options->items[i].key, key) == 0)
            return true;
    }

    memset(&item, 0, sizeof(item));
    if (strlen(key) >= sizeof(item.key))
        return false;
    memcpy(item.key, key, strlen(key) + 1U);

    separator = strchr(legacy_definition, ';');
    if (separator == NULL)
        return false;
    gx_copy_description(item.description, sizeof(item.description),
                        legacy_definition,
                        (size_t)(separator - legacy_definition));

    cursor = separator + 1;
    while (*cursor != '\0' &&
           item.value_count < GX_CORE_OPTION_VALUES_MAX) {
        const char *end = strchr(cursor, '|');
        const size_t length = end != NULL
            ? (size_t)(end - cursor) : strlen(cursor);
        char *destination = item.values[item.value_count];

        if (gx_copy_trimmed(destination, GX_CORE_OPTION_VALUE_MAX,
                            cursor, length))
            ++item.value_count;
        if (end == NULL)
            break;
        cursor = end + 1;
    }

    if (item.value_count == 0U)
        return false;

    /* Libretro's legacy variable list puts its default value first. */
    item.selected_index = 0U;
    options->items[options->count++] = item;
    ++options->revision;
    return true;
}

size_t gx_core_options_count(const gx_core_options *options)
{
    return options != NULL ? options->count : 0U;
}

const gx_core_option *gx_core_options_get(const gx_core_options *options,
                                           size_t index)
{
    if (options == NULL || index >= options->count)
        return NULL;
    return &options->items[index];
}

bool gx_core_options_get_value(const gx_core_options *options,
                               const char *key,
                               const char **value)
{
    size_t i;

    if (options == NULL || key == NULL || value == NULL)
        return false;
    for (i = 0U; i < options->count; ++i) {
        const gx_core_option *item = &options->items[i];
        if (strcmp(item->key, key) == 0) {
            if (item->value_count == 0U ||
                item->selected_index >= item->value_count)
                return false;
            *value = item->values[item->selected_index];
            return true;
        }
    }
    return false;
}

bool gx_core_options_select(gx_core_options *options,
                            size_t option_index,
                            size_t value_index)
{
    gx_core_option *item;

    if (options == NULL || option_index >= options->count)
        return false;
    item = &options->items[option_index];
    if (value_index >= item->value_count)
        return false;
    if (item->selected_index != value_index) {
        item->selected_index = value_index;
        options->updated = true;
        ++options->revision;
    }
    return true;
}

bool gx_core_options_set_value(gx_core_options *options,
                               const char *key,
                               const char *value)
{
    size_t i;
    size_t j;

    if (options == NULL || key == NULL || value == NULL)
        return false;
    for (i = 0U; i < options->count; ++i) {
        gx_core_option *item = &options->items[i];
        if (strcmp(item->key, key) != 0)
            continue;
        for (j = 0U; j < item->value_count; ++j) {
            if (strcmp(item->values[j], value) == 0)
                return gx_core_options_select(options, i, j);
        }
        return false;
    }
    return false;
}

bool gx_core_options_take_update(gx_core_options *options)
{
    bool changed;

    if (options == NULL)
        return false;
    changed = options->updated;
    options->updated = false;
    return changed;
}

uint32_t gx_core_options_revision(const gx_core_options *options)
{
    return options != NULL ? options->revision : 0U;
}
