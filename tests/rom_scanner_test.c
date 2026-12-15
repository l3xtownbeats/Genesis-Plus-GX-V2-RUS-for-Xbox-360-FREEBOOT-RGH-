#define _XOPEN_SOURCE 700
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "library_menu.h"
#include "library/rom_scanner.h"

static void write_bytes(const char *path, const char *bytes)
{
    FILE *file = fopen(path, "wb");
    assert(file != NULL);
    assert(fwrite(bytes, 1U, strlen(bytes), file) == strlen(bytes));
    assert(fclose(file) == 0);
}

int main(void)
{
    char root[] = "/tmp/gx-rom-scan-XXXXXX";
    char nested[256];
    char md_path[256];
    char sms_path[256];
    char zip_path[256];
    char error[160];
    gx_rom_library library = { 0 };

    assert(mkdtemp(root) != NULL);
    snprintf(nested, sizeof(nested), "%s/nested", root);
    assert(mkdir(nested, 0700) == 0);
    snprintf(md_path, sizeof(md_path), "%s/Sonic_2.MD", root);
    snprintf(sms_path, sizeof(sms_path), "%s/Game.sms", nested);
    snprintf(zip_path, sizeof(zip_path), "%s/not_a_rom.zip", nested);
    write_bytes(md_path, "123456789");
    write_bytes(sms_path, "sms-data");
    write_bytes(zip_path, "zip-data");

    assert(gx_rom_library_scan(&library, root, error, sizeof(error)));
    assert(library.game_count == 2U);
    assert(strcmp(library.games[0].title, "Game") == 0);
    assert(strcmp(library.games[1].title, "Sonic 2") == 0);
    assert(strcmp(library.games[1].crc32, "CBF43926") == 0);
    assert(strcmp(library.games[1].cover_path, "game:/covers/CBF43926.dds") == 0);
    assert(library.games[1].launch_state == GX_LIBRARY_LAUNCH_CORE_UNAVAILABLE);

    gx_rom_library_destroy(&library);
    remove(zip_path);
    remove(sms_path);
    remove(md_path);
    rmdir(nested);
    rmdir(root);
    return 0;
}
