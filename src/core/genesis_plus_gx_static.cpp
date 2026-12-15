#include "core/genesis_plus_gx_static.h"

#include <libretro.h>

extern "C" unsigned gx_genesis_plus_gx_linked_api_version(void)
{
    return retro_api_version();
}
