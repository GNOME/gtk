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
#include "gdkconfig.h"

#include <cairo.h>

#include "gdkdebugprivate.h"
#include "gdkframeclockidleprivate.h"

#include "gdkharmonydisplay-private.h"
#include "gdkharmonydnd-private.h"
#include "gdkharmonyevents-private.h"
#include "gdkharmonysurface-private.h"

G_DEFINE_TYPE (GdkHarmonySurface, gdk_harmony_surface, GDK_TYPE_SURFACE)

cairo_surface_t *
_gdk_harmony_surface_ensure_buffer (GdkHarmonySurface *self,
                                    int width,
                                    int height)
{
  if (width <= 0 || height <= 0)
    return NULL;

  if (self->buffer != NULL &&
      self->buffer_width == width &&
      self->buffer_height == height)
    return self->buffer;

  g_clear_pointer (&self->buffer, cairo_surface_destroy);
  self->buffer = cairo_image_surface_create (CAIRO_FORMAT_ARGB32, width, height);
  self->buffer_width = width;
  self->buffer_height = height;

  return self->buffer;
}

void
_gdk_harmony_surface_set_buffer (GdkHarmonySurface *self,
                                 cairo_surface_t *buffer)
{
  if (self->buffer == buffer)
    return;

  g_clear_pointer (&self->buffer, cairo_surface_destroy);
  self->buffer = buffer;
  if (buffer != NULL)
    {
      self->buffer_width = cairo_image_surface_get_width (buffer);
      self->buffer_height = cairo_image_surface_get_height (buffer);
    }
  else
    {
      self->buffer_width = 0;
      self->buffer_height = 0;
    }
}

cairo_surface_t *
_gdk_harmony_surface_get_buffer (GdkHarmonySurface *self)
{
  return self->buffer;
}

void
_gdk_harmony_surface_apply_frame (GdkHarmonySurface *self,
                                  int x,
                                  int y,
                                  int width,
                                  int height)
{
  GdkSurface *surface = GDK_SURFACE (self);
  gboolean changed = (x != surface->x || y != surface->y ||
                      width != surface->width || height != surface->height);

  surface->x = x;
  surface->y = y;
  surface->width = width;
  surface->height = height;

  if (changed)
    {
      _gdk_surface_update_size (surface);
      gdk_surface_invalidate_rect (surface, NULL);
      gdk_surface_request_layout (surface);
      _gdk_harmony_display_schedule_present (gdk_harmony_display_get_instance ());
    }
}

static void
gdk_harmony_surface_hide (GdkSurface *surface)
{
  GdkHarmonySurface *self = GDK_HARMONY_SURFACE (surface);
  GdkHarmonyDisplay *display = GDK_HARMONY_DISPLAY (gdk_surface_get_display (surface));

  display->toplevels = g_list_remove (display->toplevels, self);
  display->popups = g_list_remove (display->popups, self);

  gdk_surface_set_is_mapped (surface, FALSE);
  _gdk_harmony_display_schedule_present (display);
}

static void
gdk_harmony_surface_get_geometry (GdkSurface *surface,
                                  int *x,
                                  int *y,
                                  int *width,
                                  int *height)
{
  if (x)
    *x = surface->x;
  if (y)
    *y = surface->y;
  if (width)
    *width = surface->width;
  if (height)
    *height = surface->height;
}

static void
gdk_harmony_surface_get_root_coords (GdkSurface *surface,
                                     int x,
                                     int y,
                                     int *root_x,
                                     int *root_y)
{
  if (root_x)
    *root_x = surface->x + x;
  if (root_y)
    *root_y = surface->y + y;
}

static gboolean
gdk_harmony_surface_get_device_state (GdkSurface *surface,
                                      GdkDevice *device,
                                      double *x,
                                      double *y,
                                      GdkModifierType *mask)
{
  double root_x = 0;
  double root_y = 0;
  GdkModifierType state = 0;

  _gdk_harmony_events_get_pointer_state (&root_x, &root_y, &state);

  if (x)
    *x = root_x - surface->x;
  if (y)
    *y = root_y - surface->y;
  if (mask)
    *mask = state;

  return TRUE;
}

static void
gdk_harmony_surface_set_input_region (GdkSurface *surface,
                                      cairo_region_t *region)
{
}

static void
gdk_harmony_surface_destroy (GdkSurface *surface,
                             gboolean foreign_destroy)
{
  GdkHarmonySurface *self = GDK_HARMONY_SURFACE (surface);
  GdkHarmonyDisplay *display = GDK_HARMONY_DISPLAY (gdk_surface_get_display (surface));
  GdkFrameClock *clock = gdk_surface_get_frame_clock (surface);

  display->toplevels = g_list_remove (display->toplevels, self);
  display->popups = g_list_remove (display->popups, self);
  _gdk_harmony_events_forget_surface (self);
  g_clear_pointer (&self->buffer, cairo_surface_destroy);
  self->buffer_width = 0;
  self->buffer_height = 0;

  if (clock != NULL && surface->parent != NULL)
    g_object_run_dispose (G_OBJECT (clock));

  _gdk_harmony_display_schedule_present (display);
}

static double
gdk_harmony_surface_get_scale (GdkSurface *surface)
{
  GdkHarmonySurface *self = GDK_HARMONY_SURFACE (surface);
  GdkHarmonyDisplay *display = gdk_harmony_display_get_instance ();

  if (display != NULL && display->scale > 0)
    return display->scale;
  if (self->scale > 0)
    return self->scale;

  return 1.0;
}

static gboolean
gdk_harmony_surface_compute_size (GdkSurface *surface)
{
  return FALSE;
}

static GdkDrag *
gdk_harmony_surface_drag_begin (GdkSurface         *surface,
                                GdkDevice          *device,
                                GdkContentProvider *content,
                                GdkDragAction       actions,
                                double              dx,
                                double              dy)
{
  return _gdk_harmony_surface_drag_begin (surface, device, content,
                                          actions, dx, dy);
}

static void
gdk_harmony_surface_constructed (GObject *object)
{
  GdkHarmonySurface *self = GDK_HARMONY_SURFACE (object);
  GdkSurface *surface = GDK_SURFACE (object);
  GdkHarmonyDisplay *display = gdk_harmony_display_get_instance ();
  GdkFrameClock *frame_clock;

  self->scale = display != NULL ? display->scale : 1.0;
  if (self->scale <= 0)
    self->scale = 1.0;

  frame_clock = _gdk_frame_clock_idle_new ();
  gdk_surface_set_frame_clock (surface, frame_clock);
  g_object_unref (frame_clock);

  G_OBJECT_CLASS (gdk_harmony_surface_parent_class)->constructed (object);
}

static void
gdk_harmony_surface_finalize (GObject *object)
{
  GdkHarmonySurface *self = GDK_HARMONY_SURFACE (object);

  g_clear_pointer (&self->buffer, cairo_surface_destroy);

  G_OBJECT_CLASS (gdk_harmony_surface_parent_class)->finalize (object);
}

static void
gdk_harmony_surface_class_init (GdkHarmonySurfaceClass *klass)
{
  GObjectClass *object_class = G_OBJECT_CLASS (klass);
  GdkSurfaceClass *surface_class = GDK_SURFACE_CLASS (klass);

  object_class->constructed = gdk_harmony_surface_constructed;
  object_class->finalize = gdk_harmony_surface_finalize;

  surface_class->hide = gdk_harmony_surface_hide;
  surface_class->get_geometry = gdk_harmony_surface_get_geometry;
  surface_class->get_root_coords = gdk_harmony_surface_get_root_coords;
  surface_class->get_device_state = gdk_harmony_surface_get_device_state;
  surface_class->set_input_region = gdk_harmony_surface_set_input_region;
  surface_class->destroy = gdk_harmony_surface_destroy;
  surface_class->get_scale = gdk_harmony_surface_get_scale;
  surface_class->compute_size = gdk_harmony_surface_compute_size;
  surface_class->drag_begin = gdk_harmony_surface_drag_begin;
}

static void
gdk_harmony_surface_init (GdkHarmonySurface *self)
{
}

void
_gdk_harmony_surface_forget_surface (GdkHarmonySurface *self)
{
}