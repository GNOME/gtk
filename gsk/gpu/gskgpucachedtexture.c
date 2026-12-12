#include "config.h"

#include "gskgpucachedtextureprivate.h"

#include "gskgpucacheprivate.h"
#include "gskgpucachedprivate.h"
#include "gskgpuimageprivate.h"

#include "gdktextureprivate.h"

typedef struct _GskGpuCachedTexture GskGpuCachedTexture;

struct _GskGpuCachedTexture
{
  GskGpuCached parent;

  /* atomic */ int use_count; /* We count the use by the cache (via the linked
                               * list) and by the texture (via render data or
                               * weak ref.
                               */

  GdkTexture *texture;
  GskGpuImage *image;
  GdkColorState *color_state; /* can be NULL */
};

static void
gsk_gpu_cached_texture_finalize (GskGpuCached *cached)
{
  GskGpuCachedTexture *self = (GskGpuCachedTexture *) cached;

  g_clear_object (&self->image);

  gsk_gpu_cache_remove (cached->cache, cached);

  /* If the cached item itself is still in use by the texture, we leave
   * it to the weak ref or render data to free it.
   */
  if (g_atomic_int_dec_and_test (&self->use_count))
    {
      g_free (self);
      return;
    }
}

static inline gboolean
gsk_gpu_cached_texture_is_invalid (GskGpuCachedTexture *self)
{
  /* If the use count is less than 2, the orignal texture has died,
   * and the memory may have been reused for a new texture, so we
   * can't hand out the image that is for the original texture.
   */
  return g_atomic_int_get (&self->use_count) < 2;
}

static gboolean
gsk_gpu_cached_texture_should_collect (GskGpuCached *cached,
                                       gint64        cache_timeout,
                                       gint64        timestamp)
{
  GskGpuCachedTexture *self = (GskGpuCachedTexture *) cached;

  return gsk_gpu_cached_is_old (cached, cache_timeout, timestamp) ||
         gsk_gpu_cached_texture_is_invalid (self);
}

static guint
gsk_gpu_cached_texture_hash (const GskGpuCached *cached)
{
  const GskGpuCachedTexture *self = (const GskGpuCachedTexture *) cached;

  return GPOINTER_TO_UINT (self->texture) ^
         (self->color_state ? GPOINTER_TO_SIZE (self->color_state) >> 16 : 0);
}

static gboolean
gsk_gpu_cached_texture_equal (const GskGpuCached *cached1,
                              const GskGpuCached *cached2)
{
  const GskGpuCachedTexture *a = (const GskGpuCachedTexture *) cached1;
  const GskGpuCachedTexture *b = (const GskGpuCachedTexture *) cached2;

  return a->texture == b->texture &&
         (a->color_state == b->color_state ||
          (a->color_state && b->color_state && gdk_color_state_equal (a->color_state, b->color_state)));
}       

static const GskGpuCachedClass GSK_GPU_CACHED_TEXTURE_CLASS =
{
  sizeof (GskGpuCachedTexture),
  "Texture",
  TRUE,
  gsk_gpu_cached_print_no_stats,
  gsk_gpu_cached_texture_finalize,
  gsk_gpu_cached_texture_should_collect,
  gsk_gpu_cached_texture_hash,
  gsk_gpu_cached_texture_equal,
};

/* Note: this function can run in an arbitrary thread, so it can
 * only access things atomically
 */
static void
gsk_gpu_cached_texture_destroy_cb (gpointer data)
{
  GskGpuCachedTexture *self = data;

  if (!gsk_gpu_cached_texture_is_invalid (self))
    {
      gsk_gpu_cached_add_dead_pixels (((GskGpuCached *) self)->cache,
                                      1,
                                      ((GskGpuCached *) self)->pixels);
    }

  if (g_atomic_int_dec_and_test (&self->use_count))
    g_free (self);
}

static GskGpuCachedTexture *
gsk_gpu_cached_texture_new (GskGpuCache   *cache,
                            GdkTexture    *texture,
                            GskGpuImage   *image,
                            GdkColorState *color_state)
{
  GskGpuCachedTexture *self;

  /* First, move any existing renderdata */
  self = gdk_texture_get_render_data (texture, cache);
  if (self)
    {
      if (gsk_gpu_cached_texture_is_invalid (self))
        {
          gdk_texture_clear_render_data (texture);
        }
      else
        {
          gdk_texture_steal_render_data (texture);
          g_object_weak_ref (G_OBJECT (texture), (GWeakNotify) gsk_gpu_cached_texture_destroy_cb, self);
          gsk_gpu_cache_add (cache, (GskGpuCached *) self);
        }
    }

  self = gsk_gpu_cached_new (cache, &GSK_GPU_CACHED_TEXTURE_CLASS);
  self->texture = texture;
  self->image = g_object_ref (image);
  self->color_state = color_state;
  ((GskGpuCached *)self)->pixels = gsk_gpu_image_get_width (image) * gsk_gpu_image_get_height (image);
  self->use_count = 2;

  if (!gdk_texture_set_render_data (texture, cache, self, gsk_gpu_cached_texture_destroy_cb))
    {
      g_object_weak_ref (G_OBJECT (texture), (GWeakNotify) gsk_gpu_cached_texture_destroy_cb, self);
      gsk_gpu_cache_add (cache, (GskGpuCached *) self);
    }

  return self;
}

GskGpuImage *
gsk_gpu_cached_texture_lookup (GskGpuCache   *self,
                               GdkTexture    *texture,
                               GdkColorState *color_state)
{
  GskGpuCachedTexture *cache;

  cache = gdk_texture_get_render_data (texture, self);
  /* color_state_equal() isn't necessary and if we'd use it,
   * we'd need to check for NULLs before */
  if (cache == NULL || color_state != cache->color_state)
    {
      cache = (GskGpuCachedTexture *) gsk_gpu_cache_lookup (self,
                                                            (GskGpuCached *) &(GskGpuCachedTexture) {
                                                              .parent.class = &GSK_GPU_CACHED_TEXTURE_CLASS,
                                                              .texture = texture,
                                                              .color_state = color_state,
                                                            });
    }

  if (!cache || !cache->image || gsk_gpu_cached_texture_is_invalid (cache))
    return NULL;

  gsk_gpu_cached_use ((GskGpuCached *) cache);

  return g_object_ref (cache->image);
}

void
gsk_gpu_cached_texture_cache (GskGpuCache   *self,
                              GdkTexture    *texture,
                              GskGpuImage   *image,
                              GdkColorState *color_state)
{
  GskGpuCachedTexture *cache;

  cache = gsk_gpu_cached_texture_new (self, texture, image, color_state);
  if (cache == NULL)
    return;

  gsk_gpu_cached_use ((GskGpuCached *) cache);
}

