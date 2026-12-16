#include "config.h"

#include "gskgpucachedprivate.h"

#include "gskgpucachedatlasprivate.h"

gboolean
gsk_gpu_cached_is_old (GskGpuCached *cached,
                       gint64        cache_timeout,
                       gint64        timestamp)
{
  if (cache_timeout < 0)
    return FALSE;
  else
    return timestamp - cached->timestamp > cache_timeout;
}

void
gsk_gpu_cached_set_stale (GskGpuCached *cached,
                          gboolean      stale)
{
  if (cached->stale == stale)
    return;

  cached->stale = stale;

  if (cached->atlas)
    gsk_gpu_cached_atlas_set_item_stale (cached->atlas, cached, stale);
}

void
gsk_gpu_cached_print_no_stats (GskGpuCache *cache,
                               GString     *string)
{
}

/*
 * Take integers and turn them into integers with uniform distribution.
 * See https://github.com/skeeto/hash-prospector where this was taken from.
 */
static guint
integer_hash (guint x)
{
  x ^= x >> 16;
  x *= 0x7feb352d;
  x ^= x >> 15;
  x *= 0x846ca68b;
  x ^= x >> 16;
  return x;
}

guint
gsk_gpu_cached_hash (const GskGpuCached *cached)
{
  const GskGpuCachedClass *class = cached->class;
  guint hash;

  hash = class->hash (cached);
  hash ^= GPOINTER_TO_SIZE (class) >> 4;
  hash = integer_hash (hash);

  return hash;
}

gboolean
gsk_gpu_cached_equal (const GskGpuCached *cached1,
                      const GskGpuCached *cached2)
{
  if (cached1->class != cached2->class)
    return FALSE;

  return cached1->class->equal (cached1, cached2);
}

