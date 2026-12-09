#pragma once

#include "gskgputypesprivate.h"

G_BEGIN_DECLS

typedef struct _GskGpuCached GskGpuCached;
typedef struct _GskGpuCachedClass GskGpuCachedClass;
typedef struct _GskGpuCachedAtlas GskGpuCachedAtlas;

struct _GskGpuCachedClass
{
  gsize size;
  const char *name;
  gboolean frees_memory_itself;
  guint32     id;
  GHashFunc   hash;
  GEqualFunc  equal;

  void                  (* print_stats)                 (GskGpuCache            *cache,
                                                         GString                *string);

  void                  (* finalize)                    (GskGpuCached           *cached);
  gboolean              (* should_collect)              (GskGpuCached           *cached,
                                                         gint64                  cache_timeout,
                                                         gint64                  timestamp);
  gconstpointer         (* key_of)                      (GskGpuCached           *cached);
  gboolean              (* is_valid)                    (GskGpuCached           *cached);
};

struct _GskGpuCached
{
  const GskGpuCachedClass *class;

  GskGpuCache *cache;
  GskGpuCachedAtlas *atlas;
  gsize atlas_slot;
  GskGpuCached *next;
  GskGpuCached *prev;

  GskGpuCached *hash_next;
  guint32       hash;
  gboolean      indexed;
  gboolean      retired;

  gint64 timestamp;
  gboolean stale;
  guint pixels;   /* For glyphs and textures, pixels. For atlases, alive pixels */
};

struct _GskGpuCachePrivate
{
  GQueue atlas_queue;
};

gpointer                gsk_gpu_cached_new                              (GskGpuCache                    *cache,
                                                                         const GskGpuCachedClass        *class);
gpointer                gsk_gpu_cached_new_from_atlas                   (GskGpuCache                    *cache,
                                                                         const GskGpuCachedClass        *class,
                                                                         gsize                           width,
                                                                         gsize                           height);
void                    gsk_gpu_cached_free                             (GskGpuCached                   *cached);

void                    gsk_gpu_cached_use                              (GskGpuCached                   *cached);
gboolean                gsk_gpu_cached_is_old                           (GskGpuCached                   *cached,
                                                                         gint64                          cache_timeout,
                                                                         gint64                          timestamp);

void                    gsk_gpu_cached_print_no_stats                   (GskGpuCache                    *cache,
                                                                         GString                        *string);
GskGpuImage *           gsk_gpu_cached_get_atlas_image                  (GskGpuCached                   *cached);
const cairo_rectangle_int_t *
                        gsk_gpu_cached_get_atlas_area                   (GskGpuCached                   *cached);

void                    gsk_gpu_cached_set_stale                        (GskGpuCached                   *cached,
                                                                         gboolean                        stale);

gconstpointer           gsk_gpu_cached_key                              (GskGpuCached             *cached);
gpointer                gsk_gpu_cache_lookup                            (GskGpuCache              *cache,
                                                                         const GskGpuCachedClass  *class,
                                                                         gconstpointer             key);
gpointer                gsk_gpu_cache_publish                           (GskGpuCached             *candidate);
void                    gsk_gpu_cache_lookup_batch                      (GskGpuCache              *cache,
                                                                         const GskGpuCachedClass  *class,
                                                                         gconstpointer const      *keys,
                                                                         GskGpuCached            **results,
                                                                         gsize                     n_keys);

G_END_DECLS
