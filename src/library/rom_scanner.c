#define _XOPEN_SOURCE 700
#include "rom_scanner.h"

#include <ctype.h>
#include <dirent.h>
#include <errno.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

enum {
    GX_ROM_PATH_BYTES = 1024,
    GX_ROM_MAX_DEPTH = 16,
    GX_ROM_MAX_COUNT = 4096,
    GX_ROM_READ_BYTES = 16384
};

static void gx_set_error(char *error, size_t capacity, const char *message)
{
    if (error != NULL && capacity > 0U)
        snprintf(error, capacity, "%s", message != NULL ? message : "unknown error");
}

static char *gx_duplicate(const char *source)
{
    size_t bytes;
    char *copy;

    if (source == NULL)
        return NULL;
    bytes = strlen(source) + 1U;
    copy = (char *)malloc(bytes);
    if (copy != NULL)
        memcpy(copy, source, bytes);
    return copy;
}

static bool gx_extension_is_supported(const char *name, gx_library_system *system)
{
    const char *dot;
    char extension[8];
    size_t length;
    size_t i;

    if (name == NULL || system == NULL)
        return false;

    dot = strrchr(name, '.');
    if (dot == NULL || dot[1] == '\0')
        return false;

    length = strlen(dot);
    if (length >= sizeof(extension))
        return false;

    for (i = 0U; i <= length; ++i)
        extension[i] = (char)tolower((unsigned char)dot[i]);

    if (strcmp(extension, ".md") == 0 ||
        strcmp(extension, ".gen") == 0 ||
        strcmp(extension, ".smd") == 0) {
        *system = GX_LIBRARY_SYSTEM_MEGA_DRIVE;
        return true;
    }
    if (strcmp(extension, ".sms") == 0) {
        *system = GX_LIBRARY_SYSTEM_MASTER_SYSTEM;
        return true;
    }
    if (strcmp(extension, ".gg") == 0) {
        *system = GX_LIBRARY_SYSTEM_GAME_GEAR;
        return true;
    }
    if (strcmp(extension, ".sg") == 0) {
        *system = GX_LIBRARY_SYSTEM_SG1000;
        return true;
    }
    if (strcmp(extension, ".bin") == 0) {
        *system = GX_LIBRARY_SYSTEM_UNKNOWN;
        return true;
    }
    return false;
}

static uint32_t gx_crc32_file(const char *path, bool *ok)
{
    FILE *file;
    uint8_t buffer[GX_ROM_READ_BYTES];
    size_t count;
    uint32_t crc = 0xFFFFFFFFU;

    *ok = false;
    file = fopen(path, "rb");
    if (file == NULL)
        return 0U;

    while ((count = fread(buffer, 1U, sizeof(buffer), file)) > 0U) {
        size_t i;
        for (i = 0U; i < count; ++i) {
            unsigned bit;
            crc ^= buffer[i];
            for (bit = 0U; bit < 8U; ++bit)
                crc = (crc >> 1U) ^ (0xEDB88320U & (0U - (crc & 1U)));
        }
    }

    *ok = !ferror(file);
    fclose(file);
    return *ok ? ~crc : 0U;
}

static char *gx_make_title(const char *filename)
{
    const char *dot = strrchr(filename, '.');
    const size_t length = dot != NULL ? (size_t)(dot - filename) : strlen(filename);
    char *title = (char *)malloc(length + 1U);
    size_t i;

    if (title == NULL)
        return NULL;
    memcpy(title, filename, length);
    title[length] = '\0';
    for (i = 0U; i < length; ++i) {
        if (title[i] == '_')
            title[i] = ' ';
    }
    return title;
}

static int gx_compare_games(const void *left, const void *right)
{
    const gx_library_game *a = (const gx_library_game *)left;
    const gx_library_game *b = (const gx_library_game *)right;
    const char *x = a->title != NULL ? a->title : "";
    const char *y = b->title != NULL ? b->title : "";

    while (*x != '\0' && *y != '\0') {
        const int cx = tolower((unsigned char)*x);
        const int cy = tolower((unsigned char)*y);
        if (cx != cy)
            return cx - cy;
        ++x;
        ++y;
    }
    if (*x != '\0')
        return 1;
    if (*y != '\0')
        return -1;
    return 0;
}

static bool gx_append_game(gx_rom_library *library,
                           const char *path,
                           const char *filename,
                           const struct stat *info,
                           gx_library_system system)
{
    gx_library_game *grown;
    gx_library_game game;
    char crc_text[9];
    char cover_path[GX_ROM_PATH_BYTES];
    bool crc_ok;
    uint32_t crc;

    if (library->game_count >= GX_ROM_MAX_COUNT)
        return false;

    memset(&game, 0, sizeof(game));
    game.title = gx_make_title(filename);
    game.rom_path = gx_duplicate(path);
    crc = gx_crc32_file(path, &crc_ok);
    if (crc_ok) {
        snprintf(crc_text, sizeof(crc_text), "%08X", (unsigned)crc);
        snprintf(cover_path, sizeof(cover_path), "game:/covers/%s.dds", crc_text);
    } else {
        snprintf(crc_text, sizeof(crc_text), "UNKNOWN");
        cover_path[0] = '\0';
    }
    game.crc32 = gx_duplicate(crc_text);
    game.cover_path = cover_path[0] != '\0' ? gx_duplicate(cover_path) : NULL;

    if (game.title == NULL || game.rom_path == NULL || game.crc32 == NULL) {
        free((void *)game.title);
        free((void *)game.rom_path);
        free((void *)game.cover_path);
        free((void *)game.crc32);
        return false;
    }

    game.system = system;
    game.launch_state = GX_LIBRARY_LAUNCH_CORE_UNAVAILABLE;
    game.save_state_count = 0U;
    game.has_sram = false;
    game.favorite = false;
    (void)info;

    if (library->game_count == library->capacity) {
        size_t next_capacity = library->capacity == 0U ? 32U : library->capacity * 2U;
        grown = (gx_library_game *)realloc(library->games,
            next_capacity * sizeof(gx_library_game));
        if (grown == NULL) {
            free((void *)game.title);
            free((void *)game.rom_path);
            free((void *)game.cover_path);
            free((void *)game.crc32);
            return false;
        }
        library->games = grown;
        library->capacity = next_capacity;
    }

    library->games[library->game_count++] = game;
    return true;
}

static bool gx_scan_directory(gx_rom_library *library,
                              const char *root,
                              unsigned depth,
                              bool root_directory)
{
    DIR *directory;
    struct dirent *entry;

    if (depth > GX_ROM_MAX_DEPTH)
        return true;

    directory = opendir(root);
    if (directory == NULL)
        return !root_directory;

    while ((entry = readdir(directory)) != NULL) {
        char child[GX_ROM_PATH_BYTES];
        struct stat info;

        if (strcmp(entry->d_name, ".") == 0 || strcmp(entry->d_name, "..") == 0 ||
            entry->d_name[0] == '.')
            continue;

        if (snprintf(child, sizeof(child), "%s/%s", root, entry->d_name) >= (int)sizeof(child))
            continue;
        if (stat(child, &info) != 0)
            continue;

        if (S_ISDIR(info.st_mode)) {
            if (!gx_scan_directory(library, child, depth + 1U, false)) {
                closedir(directory);
                return false;
            }
        } else if (S_ISREG(info.st_mode)) {
            gx_library_system system;
            if (gx_extension_is_supported(entry->d_name, &system)) {
                if (!gx_append_game(library, child, entry->d_name, &info, system)) {
                    closedir(directory);
                    return false;
                }
            }
        }
    }

    closedir(directory);
    return true;
}

void gx_rom_library_destroy(gx_rom_library *library)
{
    size_t i;
    if (library == NULL)
        return;
    for (i = 0U; i < library->game_count; ++i) {
        free((void *)library->games[i].title);
        free((void *)library->games[i].rom_path);
        free((void *)library->games[i].cover_path);
        free((void *)library->games[i].region);
        free((void *)library->games[i].revision);
        free((void *)library->games[i].crc32);
    }
    free(library->games);
    memset(library, 0, sizeof(*library));
}

bool gx_rom_library_scan(gx_rom_library *library,
                         const char *root,
                         char *error,
                         size_t error_capacity)
{
    struct stat info;

    if (library == NULL || root == NULL || root[0] == '\0') {
        gx_set_error(error, error_capacity, "invalid ROM scan arguments");
        return false;
    }

    gx_rom_library_destroy(library);
    if (stat(root, &info) != 0 || !S_ISDIR(info.st_mode)) {
        gx_set_error(error, error_capacity, "ROM folder not found or not a directory");
        return false;
    }

    if (!gx_scan_directory(library, root, 0U, true)) {
        gx_rom_library_destroy(library);
        gx_set_error(error, error_capacity, "ROM scan stopped: allocation or entry limit");
        return false;
    }

    if (library->game_count > 1U)
        qsort(library->games, library->game_count, sizeof(gx_library_game), gx_compare_games);
    gx_set_error(error, error_capacity, "");
    return true;
}
