#include "config.h"

#include "gskgpucacheprivate.h"

#include "gskgpucachedatlasprivate.h"
#include "gskgpucachedprivate.h"
#include "gskgpudeviceprivate.h"
#include "gskgpuframeprivate.h"
#include "gskgpuimageprivate.h"

#include "gdk/gdkcolorstateprivate.h"
#include "gdk/gdkprofilerprivate.h"
#include "gdk/gdktextureprivate.h"

#include "gsk/gskdebugprivate.h"

#define ATLAS_SIZE 1024

#define MAX_ATLAS_ITEM_SIZE 256

G_STATIC_ASSERT (MAX_ATLAS_ITEM_SIZE < ATLAS_SIZE);

typedef struct _GskGpuCachedGlyph GskGpuCachedGlyph;
typedef struct _GskGpuCachedTexture GskGpuCachedTexture;
typedef struct _GskGpuCachedTile GskGpuCachedTile;

#define N_CACHE_SHARDS 64

typedef union
{
  struct
  {
    GMutex mutex;
    GHashTable *records;
  };
  guint8 padding[64];
} GskGpuCacheShard;

G_STATIC_ASSERT (sizeof (GskGpuCacheShard) == 64);

typedef struct
{
  guint32 hash;
  guint32 type_id;
  GskGpuCached *first;
} GskGpuCacheRecord;

static guint32
mix_hash (guint32 hash)
{
  hash ^= hash >> 16;
  hash *= 0x7feb352d;
  hash ^= hash >> 15;
  hash *= 0x846ca68b;
  hash ^= hash >> 16;
  return hash;
}

static guint
record_hash (gconstpointer data)
{
  const GskGpuCacheRecord *record = data;

  return record->hash ^ record->type_id;
}

static gboolean
record_equal (gconstpointer a,
              gconstpointer b)
{
  const GskGpuCacheRecord *ra = a;
  const GskGpuCacheRecord *rb = b;

  return ra->hash == rb->hash && ra->type_id == rb->type_id;
}

struct _GskGpuCacheAccounting
{
  gsize dead_textures;
  gsize dead_texture_pixels;
};

struct _GskGpuCache
{
  GObject parent_instance;

  GskGpuDevice *device;
  GThread *owner;
  int has_retired;
  gint64 timestamp;

  GskGpuCached *first_cached;
  GskGpuCached *last_cached;

  GskGpuCacheShard *shards;
  gboolean render_active;
  gboolean maintenance_requested;

  GskGpuCacheAccounting *accounting;
};

G_DEFINE_TYPE_WITH_PRIVATE (GskGpuCache, gsk_gpu_cache, G_TYPE_OBJECT)

gconstpointer
gsk_gpu_cached_key (GskGpuCached *cached)
{
  return cached;
}

static gboolean
cached_is_valid (GskGpuCached *cached)
{
  return !cached->retired &&
         (cached->class->is_valid == NULL || cached->class->is_valid (cached));
}

static GskGpuCached *
lookup_record (GskGpuCache             *cache,
               const GskGpuCachedClass *class,
               GskGpuCacheRecord       *record,
               gconstpointer            key)
{
  if (record == NULL)
    return NULL;

  for (GskGpuCached *item = record->first; item; item = item->hash_next)
    {
      if (cached_is_valid (item) && class->equal (class->key_of (item), key))
        {
          item->timestamp = cache->timestamp;
          return item;
        }
    }

  return NULL;
}

gpointer
gsk_gpu_cache_lookup (GskGpuCache             *cache,
                      const GskGpuCachedClass *class,
                      gconstpointer            key)
{
  GskGpuCacheRecord probe = { mix_hash (class->hash (key)), class->id, NULL };
  GskGpuCacheShard *shard = &cache->shards[probe.hash >> 26];
  GskGpuCached *result;

  g_assert (cache->render_active || cache->owner == g_thread_self ());

  g_mutex_lock (&shard->mutex);
  result = lookup_record (cache, class, g_hash_table_lookup (shard->records, &probe), key);
  g_mutex_unlock (&shard->mutex);

  return result;
}

gpointer
gsk_gpu_cache_publish (GskGpuCached *candidate)
{
  GskGpuCache *cache = candidate->cache;
  const GskGpuCachedClass *class = candidate->class;
  gconstpointer key = class->key_of (candidate);
  GskGpuCacheRecord probe = { mix_hash (class->hash (key)), class->id, NULL };
  GskGpuCacheShard *shard = &cache->shards[probe.hash >> 26];
  GskGpuCacheRecord *record;
  GskGpuCached *result;

  g_assert (cache->render_active || cache->owner == g_thread_self ());
  g_assert (!candidate->indexed && !candidate->retired);

  g_mutex_lock (&shard->mutex);

  record = g_hash_table_lookup (shard->records, &probe);
  result = lookup_record (cache, class, record, key);

  if (result)
    {
      candidate->retired = TRUE;
      g_atomic_int_set (&cache->has_retired, TRUE);
    }
  else
    {
      if (record == NULL)
        {
          record = g_memdup2 (&probe, sizeof probe);
          g_hash_table_add (shard->records, record);
        }

      candidate->hash = probe.hash;
      candidate->hash_next = record->first;
      candidate->indexed = TRUE;
      candidate->timestamp = cache->timestamp;
      record->first = candidate;

      result = candidate;
    }

  g_mutex_unlock (&shard->mutex);

  return result;
}

static void
cache_remove (GskGpuCached *cached)
{
  GskGpuCacheRecord probe = { cached->hash, cached->class->id, NULL };
  GskGpuCacheShard *shard = &cached->cache->shards[cached->hash >> 26];
  GskGpuCacheRecord *record;
  GskGpuCached **link;

  if (!cached->indexed)
    return;

  g_mutex_lock (&shard->mutex);

  record = g_hash_table_lookup (shard->records, &probe);

#ifndef G_DISABLE_ASSERT
  g_assert (record != NULL);
  for (link = &record->first; *link != cached; link = &(*link)->hash_next)
    g_assert (*link != NULL);
#endif

  *link = cached->hash_next;
  cached->indexed = FALSE;

  if (record->first == NULL)
    g_hash_table_remove (shard->records, record);

  g_mutex_unlock (&shard->mutex);
}

typedef struct
{
  guint32 hash;
  gsize first;
  gsize next;
} GskGpuCacheBatchGroup;

void
gsk_gpu_cache_lookup_batch (GskGpuCache              *cache,
                            const GskGpuCachedClass  *class,
                            gconstpointer const      *keys,
                            GskGpuCached            **results,
                            gsize                     n_keys)
{
  GskGpuCacheBatchGroup stack_groups[512];
  gsize stack_next[512];
  gsize stack_buckets[1024] = { 0 };
  gsize heads[N_CACHE_SHARDS] = { 0 };
  GskGpuCacheBatchGroup *heap_groups = NULL;
  gsize *heap_next = NULL;
  gsize *heap_buckets = NULL;
  GskGpuCacheBatchGroup *groups = stack_groups;
  gsize *next = stack_next;
  gsize *buckets = stack_buckets;
  gsize n_buckets = G_N_ELEMENTS (stack_buckets);
  gsize n_groups = 0;

  g_assert (cache->render_active || cache->owner == g_thread_self ());
  g_assert (n_keys <= G_MAXSIZE / (4 * sizeof (GskGpuCacheBatchGroup)));

  if (n_keys == 0)
    return;

  if (n_keys == 1)
    {
      results[0] = gsk_gpu_cache_lookup (cache, class, keys[0]);
      return;
    }

  if (n_keys > G_N_ELEMENTS (stack_groups))
    {
      while (n_buckets < n_keys * 2)
        n_buckets *= 2;

      groups = heap_groups = g_new (GskGpuCacheBatchGroup, n_keys);
      next = heap_next = g_new (gsize, n_keys);
      buckets = heap_buckets = g_new0 (gsize, n_buckets);
    }

  for (gsize i = 0; i < n_keys; i++)
    {
      guint32 hash = mix_hash (class->hash (keys[i]));
      gsize bucket = hash & (n_buckets - 1);
      GskGpuCacheBatchGroup *group;

      while (buckets[bucket] && groups[buckets[bucket] - 1].hash != hash)
        bucket = (bucket + 1) & (n_buckets - 1);

      if (buckets[bucket] == 0)
        {
          guint shard = hash >> 26;

          group = &groups[n_groups];
          *group = (GskGpuCacheBatchGroup) { hash, 0, heads[shard] };
          buckets[bucket] = heads[shard] = ++n_groups;
        }
      else
        {
          group = &groups[buckets[bucket] - 1];
        }

      next[i] = group->first;
      group->first = i + 1;
      results[i] = NULL;
    }

  for (guint i = 0; i < N_CACHE_SHARDS; i++)
    {
      GskGpuCacheShard *shard = &cache->shards[i];

      if (!heads[i])
        continue;

      g_mutex_lock (&shard->mutex);

      for (gsize at = heads[i]; at; at = groups[at - 1].next)
        {
          GskGpuCacheBatchGroup *group = &groups[at - 1];
          GskGpuCacheRecord probe = { group->hash, class->id, NULL };
          GskGpuCacheRecord *record = g_hash_table_lookup (shard->records, &probe);

          if (record == NULL)
            continue;

          for (GskGpuCached *item = record->first; item && group->first; item = item->hash_next)
            {
              gsize *link = &group->first;

              if (!cached_is_valid (item))
                continue;

              while (*link)
                {
                  gsize index = *link - 1;

                  if (class->equal (class->key_of (item), keys[index]))
                    {
                      results[index] = item;
                      item->timestamp = cache->timestamp;
                      *link = next[index];
                    }
                  else
                    link = &next[index];
                }
            }
        }

      g_mutex_unlock (&shard->mutex);
    }

  g_free (heap_groups);
  g_free (heap_next);
  g_free (heap_buckets);
}

/* {{{ Cached base class */

void
gsk_gpu_cached_free (GskGpuCached *cached)
{
  GskGpuCache *self = cached->cache;
  const GskGpuCachedClass *class = cached->class;

  g_assert (self->owner == g_thread_self ());
  g_assert (!self->render_active);

  cache_remove (cached);

  if (cached->next)
    cached->next->prev = cached->prev;
  else
    self->last_cached = cached->prev;
  if (cached->prev)
    cached->prev->next = cached->next;
  else
    self->first_cached = cached->next;

  gsk_gpu_cached_set_stale (cached, TRUE);

  class->finalize (cached);

  if (!class->frees_memory_itself)
    {
      if (cached->atlas)
        gsk_gpu_cached_atlas_deallocate (cached->atlas, cached);

      g_free (cached);
    }
}

static gboolean
gsk_gpu_cached_should_collect (GskGpuCached *cached,
                               gint64        cache_timeout,
                               gint64        timestamp)
{
  return cached->retired || cached->class->should_collect (cached, cache_timeout, timestamp);
}

gpointer
gsk_gpu_cached_new (GskGpuCache             *cache,
                    const GskGpuCachedClass *class)
{
  GskGpuCached *cached;

  g_assert (cache->owner == g_thread_self ());

  cached = g_malloc0 (class->size);

  cached->cache = cache;
  cached->class = class;

  cached->prev = cache->last_cached;
  cache->last_cached = cached;
  if (cached->prev)
    cached->prev->next = cached;
  else
    cache->first_cached = cached;

  return cached;
}

void
gsk_gpu_cached_use (GskGpuCached *cached)
{
  if (cached->indexed)
    {
      GskGpuCacheShard *shard = &cached->cache->shards[cached->hash >> 26];

      g_mutex_lock (&shard->mutex);
  cached->timestamp = cached->cache->timestamp;
      g_mutex_unlock (&shard->mutex);
    }
  else
    cached->timestamp = cached->cache->timestamp;
}

gpointer
gsk_gpu_cached_new_from_atlas (GskGpuCache             *self,
                               const GskGpuCachedClass *class,
                               gsize                    width,
                               gsize                    height)
{
  GskGpuCachePrivate *priv;
  GskGpuCachedAtlas *atlas;
  GskGpuCached *cached;

  if (width > MAX_ATLAS_ITEM_SIZE || height > MAX_ATLAS_ITEM_SIZE)
    return NULL;

  priv = gsk_gpu_cache_get_private (self);

  atlas = g_queue_peek_head (&priv->atlas_queue);

  if (atlas)
    {
      /* 1. Try the current atlas */
      cached = gsk_gpu_cached_atlas_create (atlas, class, width, height);
      if (cached)
        return cached;
      
      /* 2. It's full, try to see if the oldest atlas
       * has space again */
      atlas = g_queue_peek_tail (&priv->atlas_queue);
      cached = gsk_gpu_cached_atlas_create (atlas, class, width, height);
      if (cached)
        {
          /* It worked, use it as default by moving it to the front of the queue */
          atlas = g_queue_pop_tail (&priv->atlas_queue);
          g_queue_push_head (&priv->atlas_queue, atlas);

          return cached;
        }
    }

  /* 3. Nothing worked so far, try a new atlas
   * Note: It puts itself into the atlas queue */
  atlas = gsk_gpu_cached_atlas_new (self, ATLAS_SIZE, ATLAS_SIZE);
  return gsk_gpu_cached_atlas_create (atlas, class, width, height);
}

/* }}} */
/* {{{ CachedTexture */

struct _GskGpuCachedTexture
{
  GskGpuCached parent;

  /* atomic */ int use_count; /* Cache ownership and texture weak notification */

  GskGpuCacheAccounting *accounting;
  GdkTexture *texture;
  GskGpuImage *image;
  GdkColorState *color_state;  /* no ref because global. May be NULL */
};

static void
gsk_gpu_cached_texture_finalize (GskGpuCached *cached)
{
  GskGpuCachedTexture *self = (GskGpuCachedTexture *) cached;

  g_clear_object (&self->image);

  /* If the cached item itself is still in use by the texture, we leave
   * it to the weak notification to free it.
   */
  if (g_atomic_int_dec_and_test (&self->use_count))
    {
      gsk_gpu_cache_accounting_unref (self->accounting);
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
gsk_gpu_cached_texture_hash (gconstpointer data)
{
  const GskGpuCachedTexture *self = data;

  return g_direct_hash (self->texture) ^ g_direct_hash (self->color_state);
}

static gboolean
gsk_gpu_cached_texture_equal (gconstpointer a,
                              gconstpointer b)
{
  const GskGpuCachedTexture *ta = a;
  const GskGpuCachedTexture *tb = b;

  return ta->texture == tb->texture && ta->color_state == tb->color_state;
}

static gboolean
gsk_gpu_cached_texture_is_valid (GskGpuCached *cached)
{
  return !gsk_gpu_cached_texture_is_invalid ((GskGpuCachedTexture *) cached);
}

static const GskGpuCachedClass GSK_GPU_CACHED_TEXTURE_CLASS =
{
  .size = sizeof (GskGpuCachedTexture),
  .name = "Texture",
  .frees_memory_itself = TRUE,
  .print_stats = gsk_gpu_cached_print_no_stats,
  .finalize = gsk_gpu_cached_texture_finalize,
  .should_collect = gsk_gpu_cached_texture_should_collect,
  .id = 4,
  .key_of = gsk_gpu_cached_key,
  .hash = gsk_gpu_cached_texture_hash,
  .equal = gsk_gpu_cached_texture_equal,
  .is_valid = gsk_gpu_cached_texture_is_valid,
};

/* Note: this function can run in an arbitrary thread, so it can
 * only access things atomically
 */
static void
gsk_gpu_cached_texture_destroy_cb (gpointer data,
                                   GObject *where_the_object_was)
{
  GskGpuCachedTexture *self = data;

  if (!gsk_gpu_cached_texture_is_invalid (self))
    {
      gsk_gpu_cache_accounting_add (self->accounting,
                                      1,
                                      ((GskGpuCached *) self)->pixels);
    }

  if (g_atomic_int_dec_and_test (&self->use_count))
    {
      gsk_gpu_cache_accounting_unref (self->accounting);
    g_free (self);
    }
}

static GskGpuCachedTexture *
gsk_gpu_cached_texture_new (GskGpuCache   *cache,
                            GdkTexture    *texture,
                            GskGpuImage   *image,
                            GdkColorState *color_state)
{
  GskGpuCachedTexture *self;
  if (color_state && !GDK_IS_DEFAULT_COLOR_STATE (color_state))
    return NULL;

  self = gsk_gpu_cached_new (cache, &GSK_GPU_CACHED_TEXTURE_CLASS);
  self->accounting = gsk_gpu_cache_ref_accounting (cache);
  self->texture = texture;
  self->image = g_object_ref (image);
  self->color_state = color_state;
  ((GskGpuCached *)self)->pixels = gsk_gpu_image_get_width (image) * gsk_gpu_image_get_height (image);
  self->use_count = 2;

  g_object_weak_ref (G_OBJECT (texture), gsk_gpu_cached_texture_destroy_cb, self);
  self = gsk_gpu_cache_publish ((GskGpuCached *) self);

  return self;
}

/* }}} */
/* {{{ GskGpuCache */

GskGpuDevice *
gsk_gpu_cache_get_device (GskGpuCache *self)
{
  return self->device;
}

/*
 * gsk_gpu_cache_set_time:
 * @self: a `GskGpuCache`
 * @timestamp: time in whatever the frameclock uses
 *
 * Sets the timestamp to use for all following operations.
 * Only used outside a render phase, for idle collection.
 **/
void
gsk_gpu_cache_set_time (GskGpuCache *self,
                        gint64       timestamp)
{
  g_assert (self->owner == g_thread_self ());
  g_assert (!self->render_active);

  self->timestamp = timestamp;
}

void
gsk_gpu_cache_begin_render (GskGpuCache *self,
                            gint64 timestamp)
{
  g_assert (self->owner == g_thread_self ());
  g_assert (!self->render_active);

  self->timestamp = timestamp;
  self->render_active = TRUE;
}

void
gsk_gpu_cache_end_render (GskGpuCache *self)
{
  GskGpuCached *cached, *prev;

  g_assert (self->owner == g_thread_self ());
  g_assert (self->render_active);

  self->render_active = FALSE;

  if (!g_atomic_int_exchange (&self->has_retired, FALSE))
    return;

  for (cached = self->last_cached; cached; cached = prev)
    {
      prev = cached->prev;
      if (cached->retired)
        gsk_gpu_cached_free (cached);
    }
}

gboolean
gsk_gpu_cache_is_rendering (GskGpuCache *self)
{
  return self->render_active;
}

void
gsk_gpu_cache_request_maintenance (GskGpuCache *self)
{
  self->maintenance_requested = TRUE;
}

gboolean
gsk_gpu_cache_needs_maintenance (GskGpuCache *self)
{
  return self->maintenance_requested;
}

typedef struct
{
  guint n_items;
  guint n_stale_items;
  gsize n_pixels;
  gsize n_stale_pixels;
} GskGpuCacheData;

static void
print_cache_stats (GskGpuCache *self)
{
  GskGpuCached *cached;
  GString *message;
  GHashTable *classes = g_hash_table_new_full (g_direct_hash, g_direct_equal, NULL, g_free);
  GHashTableIter iter;
  gpointer key, value;

  for (cached = self->first_cached; cached != NULL; cached = cached->next)
    {
      GskGpuCacheData *cache_data = g_hash_table_lookup (classes, cached->class);
      if (cache_data == NULL)
        {
          cache_data = g_new0 (GskGpuCacheData, 1);
          g_hash_table_insert (classes, (gpointer) cached->class, cache_data);
        }
      cache_data->n_items++;
      cache_data->n_pixels += cached->pixels;
      if (cached->stale)
        {
          cache_data->n_stale_items++;
          cache_data->n_stale_pixels += cached->pixels;
        }
    }

  message = g_string_new ("Cached items:");
  if (g_hash_table_size (classes) == 0)
    g_string_append (message, "\n  none");
  else
    g_string_append (message, "\n  Class        Items Stale      Pixels       Stale      Info");
  g_hash_table_iter_init (&iter, classes);
  while (g_hash_table_iter_next (&iter, &key, &value))
    {
      const GskGpuCachedClass *class = key;
      const GskGpuCacheData *cache_data = value;

      g_string_append_printf (message, "\n  %-12s %5u %5u %'11zu %'11zu %3zu%% ", 
                              class->name,
                              cache_data->n_items, cache_data->n_stale_items,
                              cache_data->n_pixels, cache_data->n_stale_pixels,
                              cache_data->n_pixels ? cache_data->n_stale_pixels * 100 / cache_data->n_pixels : 0);

      class->print_stats (self, message);
    }

  gdk_debug_message ("%s", message->str);
  g_string_free (message, TRUE);
  g_hash_table_unref (classes);
}

/* Returns TRUE if everything was GC'ed */
gboolean
gsk_gpu_cache_gc (GskGpuCache *self,
                  gint64       cache_timeout)
{
  GskGpuCached *cached, *prev;
  gint64 before G_GNUC_UNUSED = GDK_PROFILER_CURRENT_TIME;
  gboolean is_empty = TRUE;

  g_assert (self->owner == g_thread_self ());
  g_assert (!self->render_active);

  g_atomic_pointer_exchange (&self->accounting->dead_textures, 0);
  g_atomic_pointer_exchange (&self->accounting->dead_texture_pixels, 0);

  for (cached = self->first_cached; cached; cached = cached->next)
    {
      if (cached->atlas)
        gsk_gpu_cached_set_stale (cached,
                                  gsk_gpu_cached_is_old (cached, cache_timeout, self->timestamp));
    }

  if (self->maintenance_requested)
    {
      GskGpuCachePrivate *priv = gsk_gpu_cache_get_private (self);

      for (GList *l = priv->atlas_queue.head; l; l = l->next)
        gsk_gpu_cached_atlas_purge_stale (l->data);
      self->maintenance_requested = FALSE;
    }

  /* We walk the cache from the end so we don't end up with prev
   * being a leftover glyph on the atlas we are freeing
   */
  for (cached = self->last_cached; cached != NULL; cached = prev)
    {
      prev = cached->prev;
      if (gsk_gpu_cached_should_collect (cached, cache_timeout, self->timestamp))
        gsk_gpu_cached_free (cached);
      else
        is_empty &= cached->stale;
    }

  if (GSK_DEBUG_CHECK (CACHE))
    print_cache_stats (self);

  gdk_profiler_end_mark (before, "Glyph cache GC", NULL);

  return is_empty;
}

GskGpuCacheAccounting *
gsk_gpu_cache_ref_accounting (GskGpuCache *self)
{
  return g_atomic_rc_box_acquire (self->accounting);
}

void
gsk_gpu_cache_accounting_unref (GskGpuCacheAccounting *accounting)
{
  g_atomic_rc_box_release (accounting);
}

void
gsk_gpu_cache_accounting_add (GskGpuCacheAccounting *accounting,
                                gsize       n_textures,
                                gsize       n_pixels)
{
  g_atomic_pointer_add (&accounting->dead_textures, n_textures);
  g_atomic_pointer_add (&accounting->dead_texture_pixels, n_pixels);
}

gsize
gsk_gpu_cache_get_dead_textures (GskGpuCache *self)
{
  return GPOINTER_TO_SIZE (g_atomic_pointer_get (&self->accounting->dead_textures));
}

gsize
gsk_gpu_cache_get_dead_texture_pixels (GskGpuCache *self)
{
  return GPOINTER_TO_SIZE (g_atomic_pointer_get (&self->accounting->dead_texture_pixels));
}

static void
gsk_gpu_cache_clear_cache (GskGpuCache *self)
{
  for (GskGpuCached *cached = self->first_cached; cached; cached = cached->next)
    {
      if (cached->prev == NULL)
        g_assert (self->first_cached == cached);
      else
        g_assert (cached->prev->next == cached);
      if (cached->next == NULL)
        g_assert (self->last_cached == cached);
      else
        g_assert (cached->next->prev == cached);
    }

  /* We clear the cache from the end so glyphs get freed before their atlas */
  while (self->last_cached)
    gsk_gpu_cached_free (self->last_cached);

  g_assert (self->last_cached == NULL);
}

static void
gsk_gpu_cache_dispose (GObject *object)
{
  GskGpuCache *self = GSK_GPU_CACHE (object);

  gsk_gpu_cache_clear_cache (self);

  gsk_gpu_cached_atlas_finish_cache (self);

  if (self->shards)
    {
      for (guint i = 0; i < N_CACHE_SHARDS; i++)
        {
          g_hash_table_unref (self->shards[i].records);
          g_mutex_clear (&self->shards[i].mutex);
        }
      g_clear_pointer (&self->shards, g_aligned_free);
    }

  G_OBJECT_CLASS (gsk_gpu_cache_parent_class)->dispose (object);
}

static void
gsk_gpu_cache_finalize (GObject *object)
{
  GskGpuCache *self = GSK_GPU_CACHE (object);

  g_clear_object (&self->device);
  gsk_gpu_cache_accounting_unref (self->accounting);

  G_OBJECT_CLASS (gsk_gpu_cache_parent_class)->finalize (object);
}

static void
gsk_gpu_cache_class_init (GskGpuCacheClass *klass)
{
  GObjectClass *object_class = G_OBJECT_CLASS (klass);

  object_class->dispose = gsk_gpu_cache_dispose;
  object_class->finalize = gsk_gpu_cache_finalize;
}

static void
gsk_gpu_cache_init (GskGpuCache *self)
{
  self->owner = g_thread_self ();
  self->accounting = g_atomic_rc_box_new0 (GskGpuCacheAccounting);
  self->shards = g_aligned_alloc0 (N_CACHE_SHARDS, sizeof (GskGpuCacheShard), 64);

  for (guint i = 0; i < N_CACHE_SHARDS; i++)
    {
      g_mutex_init (&self->shards[i].mutex);
      self->shards[i].records = g_hash_table_new_full (record_hash, record_equal, g_free, NULL);
    }
}

GskGpuImage *
gsk_gpu_cache_lookup_texture_image (GskGpuCache   *self,
                                    GdkTexture    *texture,
                                    GdkColorState *color_state)
{
  GskGpuCachedTexture *cache;
  GskGpuCachedTexture key = { .texture = texture, .color_state = color_state };

  cache = gsk_gpu_cache_lookup (self, &GSK_GPU_CACHED_TEXTURE_CLASS, &key);
  if (cache == NULL)
    return NULL;

  return g_object_ref (cache->image);
}

void
gsk_gpu_cache_cache_texture_image (GskGpuCache   *self,
                                   GdkTexture    *texture,
                                   GskGpuImage   *image,
                                   GdkColorState *color_state)
{
  gsk_gpu_cached_texture_new (self, texture, image, color_state);
}

GskGpuCache *
gsk_gpu_cache_new (GskGpuDevice *device)
{
  GskGpuCache *self;

  self = g_object_new (GSK_TYPE_GPU_CACHE, NULL);
  self->device = g_object_ref (device);

  gsk_gpu_cached_atlas_init_cache (self);

  return self;
}

GskGpuCachePrivate *
gsk_gpu_cache_get_private (GskGpuCache *self)
{
  return gsk_gpu_cache_get_instance_private (self);
}

