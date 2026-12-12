#pragma once

#include "gskgpucachedprivate.h"

G_BEGIN_DECLS

GskGpuImage *           gsk_gpu_cached_texture_lookup                   (GskGpuCache            *self,
                                                                         GdkTexture             *texture,
                                                                         GdkColorState          *color_state);
void                    gsk_gpu_cached_texture_cache                    (GskGpuCache            *self,
                                                                         GdkTexture             *texture,
                                                                         GskGpuImage            *image,
                                                                         GdkColorState          *color_state);

G_END_DECLS
