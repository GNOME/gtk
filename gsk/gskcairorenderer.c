/*
 * Copyright © 2016  Endless 
 *             2018  Benjamin Otte
 *
 * This library is free software; you can redistribute it and/or
 * modify it under the terms of the GNU Lesser General Public
 * License as published by the Free Software Foundation; either
 * version 2.1 of the License, or (at your option) any later version.
 *
 * This library is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 * Lesser General Public License for more details.
 *
 * You should have received a copy of the GNU Lesser General Public
 * License along with this library. If not, see <http://www.gnu.org/licenses/>.
 *
 * Authors: Benjamin Otte <otte@gnome.org>
 */

#include "config.h"

#include "gskcairorenderer.h"

#include "gskdebugprivate.h"
#include "gskrendererprivate.h"
#include "gskrendernodeprivate.h"
#include "gdk/gdkcairocontextprivate.h"
#include "gdk/gdkcairoprivate.h"
#include "gdk/gdkcolorstateprivate.h"
#include "gdk/gdkdrawcontextprivate.h"
#include "gdk/gdkmemorytextureprivate.h"
#include "gdk/gdkparalleltaskprivate.h"
#include "gdk/gdktextureprivate.h"

typedef struct {
  GQuark cpu_time;
  GQuark gpu_time;
} ProfileTimers;

struct _GskCairoRenderer
{
  GskRenderer parent_instance;

  GdkCairoContext *cairo_context;

  ProfileTimers profile_timers;
};

struct _GskCairoRendererClass
{
  GskRendererClass parent_class;
};

G_DEFINE_TYPE (GskCairoRenderer, gsk_cairo_renderer, GSK_TYPE_RENDERER)

static gboolean
gsk_cairo_renderer_realize (GskRenderer  *renderer,
                            GdkDisplay   *display,
                            GdkSurface   *surface,
                            gboolean      attach,
                            GError      **error)
{
  GskCairoRenderer *self = GSK_CAIRO_RENDERER (renderer);

G_GNUC_BEGIN_IGNORE_DEPRECATIONS
  if (surface)
    self->cairo_context = gdk_surface_create_cairo_context (surface);
G_GNUC_END_IGNORE_DEPRECATIONS
  if (attach && !gdk_draw_context_attach (GDK_DRAW_CONTEXT (self->cairo_context), error))
    {
      g_clear_object (&self->cairo_context);
      return FALSE;
    }

  return TRUE;
}

static void
gsk_cairo_renderer_unrealize (GskRenderer *renderer)
{
  GskCairoRenderer *self = GSK_CAIRO_RENDERER (renderer);

  if (self->cairo_context)
    {
      gdk_draw_context_detach (GDK_DRAW_CONTEXT (self->cairo_context));

      g_clear_object (&self->cairo_context);
    }
}

#define MIN_TILE_SIZE 256
#define MAX_TILE_SIZE 16383

typedef struct _GskCairoRenderTask GskCairoRenderTask;

struct _GskCairoRenderTask
{
  GskRenderNode         *root;
  guchar                *data;
  GdkMemoryLayout        layout;
  const cairo_region_t  *clip;
  graphene_point_t       offset;
  graphene_size_t        scale;
  guint                  n_tasks;
  gsize                  tile_width;
  gsize                  tile_height;

  int                    n_done;
};

static void
gsk_cairo_renderer_render_task (gpointer data)
{
  GskCairoRenderTask *task = data;
  guint i, tasks_per_row;

  tasks_per_row = (task->layout.width + task->tile_width - 1) / task->tile_width;

  for (i = g_atomic_int_add (&task->n_done, 1);
       i < task->n_tasks;
       i = g_atomic_int_add (&task->n_done, 1))
    {
      GdkMemoryLayout sub;
      cairo_surface_t *surface;
      cairo_t *cr;
      guint x, y;

      x = i % tasks_per_row;
      y = i / tasks_per_row;
      x *= task->tile_width;
      y *= task->tile_height;

      gdk_memory_layout_init_sublayout (&sub,
                                        &task->layout,
                                        &(cairo_rectangle_int_t) {
                                            x,
                                            y,
                                            MIN (task->tile_width, task->layout.width - x),
                                            MIN (task->tile_height, task->layout.height - y)
                                        });
      surface = cairo_image_surface_create_for_data (task->data + sub.planes[0].offset,
                                                     CAIRO_FORMAT_ARGB32,
                                                     sub.width, sub.height,
                                                     sub.planes[0].stride);

      cr = cairo_create (surface);
      cairo_translate (cr, - (float) x, - (float) y);
      if (task->clip)
        {
          gdk_cairo_region (cr, task->clip);
          cairo_clip (cr);
        }
      cairo_translate (cr, - task->offset.x, - task->offset.y);
      cairo_scale (cr, task->scale.width, task->scale.height);
      cairo_set_operator (cr, CAIRO_OPERATOR_CLEAR);
      cairo_paint (cr);
      cairo_set_operator (cr, CAIRO_OPERATOR_OVER);
      if (task->root)
        gsk_render_node_draw_with_color_state (task->root, cr, GDK_COLOR_STATE_SRGB);
      cairo_destroy (cr);

      cairo_surface_finish (surface);
      cairo_surface_destroy (surface);
    }
}

static void
gsk_cairo_renderer_render_threaded (GskRenderNode          *root,
                                    guchar                 *data,
                                    const GdkMemoryLayout  *layout,
                                    const cairo_region_t   *clip,
                                    const graphene_point_t *offset,
                                    const graphene_size_t  *scale)
{
  GskCairoRenderTask task = {
    .root = root,
    .data = data,
    .layout = *layout,
    .clip = clip,
    .offset = *offset,
    .scale = *scale,
    .tile_width = MAX_TILE_SIZE,
    .tile_height = MAX_TILE_SIZE,
    .n_done = 0,
  };
  guint tiles_x, tiles_y;

  tiles_x = (task.layout.width + task.tile_width - 1) / task.tile_width;
  tiles_y = (task.layout.height + task.tile_height - 1) / task.tile_height;
  if (tiles_x * tiles_y < g_get_num_processors ())
    {
      tiles_y = (g_get_num_processors () + tiles_x - 1) / tiles_x;
      task.tile_height = (task.layout.height + tiles_y - 1) / tiles_y;
      if (task.tile_height < MIN_TILE_SIZE)
        {
          task.tile_height = MIN_TILE_SIZE;
          tiles_y = (task.layout.height + task.tile_height - 1) / task.tile_height;
        }
    }
  task.n_tasks = tiles_x * tiles_y;

  gdk_parallel_task_run (gsk_cairo_renderer_render_task, &task, task.n_tasks);
}

static GdkTexture *
gsk_cairo_renderer_render_texture (GskRenderer           *renderer,
                                   GskRenderNode         *root,
                                   const graphene_rect_t *viewport)
{
  GdkMemoryLayout layout;
  GdkTexture *texture;
  GBytes *bytes;
  guchar *data;

  gdk_memory_layout_init (&layout,
                          GDK_MEMORY_DEFAULT,
                          ceil (viewport->size.width),
                          ceil (viewport->size.height),
                          4); /* cairo does 4 byte alignment internally */
  data = g_try_malloc (layout.size);
  if (data == NULL)
    {
      g_critical ("Image size %zux%zu too large", layout.width, layout.height);
      return NULL;
    }

  gsk_cairo_renderer_render_threaded (root,
                                      data,
                                      &layout,
                                      NULL,
                                      &viewport->origin,
                                      &GRAPHENE_SIZE_INIT (1, 1));

  bytes = g_bytes_new_take (data, layout.size);
  texture = gdk_memory_texture_new_from_layout (bytes,
                                                &layout,
                                                GDK_COLOR_STATE_SRGB,
                                                NULL, NULL);
  g_bytes_unref (bytes);
  return texture;
}

static void
gsk_cairo_renderer_render (GskRenderer          *renderer,
                           GskRenderNode        *root,
                           const cairo_region_t *region)
{
  GskCairoRenderer *self = GSK_CAIRO_RENDERER (renderer);
  GdkDrawContext *draw_context;
  GdkDrawContextFrame *frame;
  GdkCairoContextFrame *cframe;
  cairo_surface_t *surface;
  float scale;

  draw_context = GDK_DRAW_CONTEXT (self->cairo_context);

  frame = gdk_draw_context_begin_frame_full (draw_context,
                                             NULL,
                                             root,
                                             region);
  cframe = (GdkCairoContextFrame *) frame;

  surface = gdk_cairo_context_frame_get_surface (cframe);
  scale = gdk_surface_get_scale (gdk_draw_context_get_surface (draw_context));

  gsk_cairo_renderer_render_threaded (root,
                                      cairo_image_surface_get_data (surface),
                                      &GDK_MEMORY_LAYOUT_SIMPLE (
                                          gdk_cairo_format_to_memory_format (cairo_image_surface_get_format (surface)),
                                          cairo_image_surface_get_width (surface),
                                          cairo_image_surface_get_height (surface),
                                          cairo_image_surface_get_stride (surface)),
                                      gdk_draw_context_frame_get_damage (frame),
                                      &GRAPHENE_POINT_INIT (0, 0),
                                      &GRAPHENE_SIZE_INIT (scale, scale));

  gdk_draw_context_end_frame_full (GDK_DRAW_CONTEXT (self->cairo_context), NULL);
}

static void
gsk_cairo_renderer_class_init (GskCairoRendererClass *klass)
{
  GskRendererClass *renderer_class = GSK_RENDERER_CLASS (klass);

  renderer_class->realize = gsk_cairo_renderer_realize;
  renderer_class->unrealize = gsk_cairo_renderer_unrealize;
  renderer_class->render = gsk_cairo_renderer_render;
  renderer_class->render_texture = gsk_cairo_renderer_render_texture;
}

static void
gsk_cairo_renderer_init (GskCairoRenderer *self)
{
}

/**
 * gsk_cairo_renderer_new:
 *
 * Creates a new Cairo renderer.
 *
 * The Cairo renderer is the fallback renderer drawing in ways similar
 * to how GTK 3 drew its content. Its primary use is as comparison tool.
 *
 * The Cairo renderer is incomplete. It cannot render 3D transformed
 * content and will instead render an error marker. Its usage should be
 * avoided.
 *
 * Returns: a new Cairo renderer.
 **/
GskRenderer *
gsk_cairo_renderer_new (void)
{
  return g_object_new (GSK_TYPE_CAIRO_RENDERER, NULL);
}
