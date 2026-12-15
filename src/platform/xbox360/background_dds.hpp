#ifndef GX_XBOX360_BACKGROUND_DDS_HPP
#define GX_XBOX360_BACKGROUND_DDS_HPP

#include <stdbool.h>
#include "xsdk/texture.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct gx_xbox360_background {
    XsdkTexture texture;
    bool ready;
} gx_xbox360_background;

bool gx_xbox360_background_load(gx_xbox360_background *background, const char *path);
void gx_xbox360_background_free(gx_xbox360_background *background);

#ifdef __cplusplus
}
#endif

#endif
