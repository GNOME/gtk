/*
 * Copyright (c) 2026 The GTK Team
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
 * SPDX-License-Identifier: LGPL-2.1-or-later
 */

#include "config.h"

#include <cairo.h>

#include "gdkharmonycairocontext-private.h"
#include "gdkharmonydisplay-private.h"
#include "gdkharmonysurface-private.h"

struct _GdkHarmonyCairoContext
{
  GdkCairoContext parent_instance;

  guint buffer_width;
  guint buffer_height;
};

struct _GdkHarmonyCairoContextClass
{
  GdkCairoContextClass parent_class;
};

G_DEFINE_TYPE (GdkHarmonyCairoContext, gdk_harmony_cairo_context, GDK_TYPE_CAIRO_CONTEXT)

static void
gdk_harmony_cairo_context_begin_frame (GdkDrawContext *draw_context,
                                       GdkDrawContextFrame *frame,
                                       gpointer context_data)
{
  GdkHarmonyCairoContext *self = GDK_HARMONY_CAIRO_CONTEXT (draw_context);
  GdkCairoContextFrame *cframe = (GdkCairoContextFrame *) frame;
  GdkSurface *surface = gdk_draw_context_get_surface (draw_context);
  GdkHarmonySurface *surface_impl = GDK_HARMONY_SURFACE (surface);
  cairo_surface_t *buffer;
  gboolean new_buffer;

  new_buffer = (self->buffer_width != frame->buffer_width ||
                self->buffer_height != frame->buffer_height ||
                _gdk_harmony_surface_get_buffer (surface_impl) == NULL);

  buffer = _gdk_harmony_surface_ensure_buffer (surface_impl,
                                                frame->buffer_width,
                                                frame->buffer_height);
  if (buffer != NULL && new_buffer)
    {
      cairo_rectangle_int_t all = { 0, 0, frame->buffer_width, frame->buffer_height };
      cairo_region_t *region = cairo_region_create_rectangle (&all);

      gdk_draw_context_frame_add_damage (frame, region);
      cairo_region_destroy (region);
      self->buffer_width = frame->buffer_width;
      self->buffer_height = frame->buffer_height;
    }

  if (buffer != NULL)
    gdk_cairo_context_frame_set_surface (cframe, cairo_surface_reference (buffer));
  else
    gdk_cairo_context_frame_set_surface (cframe, cairo_image_surface_create (CAIRO_FORMAT_ARGB32, 1, 1));

  gdk_draw_context_frame_gpu_complete (frame, 0);
}

static void
gdk_harmony_cairo_context_end_frame (GdkDrawContext *draw_context,
                                     GdkDrawContextFrame *frame,
                                     gpointer context_data)
{
  GdkCairoContextFrame *cframe = (GdkCairoContextFrame *) frame;
  GdkDisplay *display = gdk_draw_context_get_display (draw_context);

  gdk_cairo_context_frame_set_surface (cframe, NULL);
  _gdk_harmony_display_schedule_present (GDK_HARMONY_DISPLAY (display));
}

static void
gdk_harmony_cairo_context_surface_resized (GdkDrawContext *draw_context)
{
  GdkHarmonyCairoContext *self = GDK_HARMONY_CAIRO_CONTEXT (draw_context);

  self->buffer_width = 0;
  self->buffer_height = 0;
}

static void
gdk_harmony_cairo_context_class_init (GdkHarmonyCairoContextClass *klass)
{
  GdkDrawContextClass *draw_context_class = GDK_DRAW_CONTEXT_CLASS (klass);

  draw_context_class->begin_frame = gdk_harmony_cairo_context_begin_frame;
  draw_context_class->end_frame = gdk_harmony_cairo_context_end_frame;
  draw_context_class->surface_resized = gdk_harmony_cairo_context_surface_resized;
}

static void
gdk_harmony_cairo_context_init (GdkHarmonyCairoContext *self)
{
}
