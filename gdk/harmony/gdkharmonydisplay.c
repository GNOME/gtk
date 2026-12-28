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

#include <math.h>
#include <poll.h>
#include <string.h>
#include <unistd.h>

#include <cairo.h>
#include <stdbool.h>
#include <native_buffer/native_buffer.h>
#include <native_window/external_window.h>

#include "gdkdebugprivate.h"

#include "gdkharmonycairocontext-private.h"
#include "gdkharmonyclipboard-private.h"
#include "gdkharmonyevents-private.h"
#include "gdkharmonydisplay-private.h"
#include "gdkharmonyglcontext-private.h"
#include "gdkharmonyinit-private.h"
#include "gdkharmonykeymap-private.h"
#include "gdkharmonysurface-private.h"

static GdkHarmonyDisplay *the_display;

GdkHarmonyDisplay *
gdk_harmony_display_get_instance (void)
{
  return the_display;
}

/* Emit queued input events at GDK_PRIORITY_EVENTS from the GLib context. */
typedef struct
{
  GSource source;
  GdkDisplay *display;
} GdkHarmonyEventSource;

static gboolean
gdk_harmony_event_source_prepare (GSource *source,
                                  int *timeout)
{
  GdkDisplay *display = ((GdkHarmonyEventSource *) source)->display;

  *timeout = -1;

  return _gdk_event_queue_find_first (display) != NULL;
}

static gboolean
gdk_harmony_event_source_check (GSource *source)
{
  GdkDisplay *display = ((GdkHarmonyEventSource *) source)->display;

  return _gdk_event_queue_find_first (display) != NULL;
}

static gboolean
gdk_harmony_event_source_dispatch (GSource *source,
                                   GSourceFunc callback,
                                   gpointer user_data)
{
  GdkDisplay *display = ((GdkHarmonyEventSource *) source)->display;
  GdkEvent *event = gdk_display_get_event (display);

  if (event != NULL)
    {
      _gdk_event_emit (event);
      gdk_event_unref (event);
    }

  return G_SOURCE_CONTINUE;
}

static GSourceFuncs gdk_harmony_event_source_funcs = {
  gdk_harmony_event_source_prepare,
  gdk_harmony_event_source_check,
  gdk_harmony_event_source_dispatch,
  NULL,
};

static void
gdk_harmony_display_attach_event_source (GdkHarmonyDisplay *self)
{
  GSource *source = g_source_new (&gdk_harmony_event_source_funcs,
                                  sizeof (GdkHarmonyEventSource));

  ((GdkHarmonyEventSource *) source)->display = GDK_DISPLAY (self);
  g_source_set_static_name (source, "GDK harmony event source");
  g_source_set_priority (source, GDK_PRIORITY_EVENTS);
  g_source_set_can_recurse (source, TRUE);
  g_source_attach (source, NULL);
  g_source_unref (source);
}

G_DEFINE_TYPE (GdkHarmonyDisplay, gdk_harmony_display, GDK_TYPE_DISPLAY)

static const char *
gdk_harmony_display_get_name (GdkDisplay *display)
{
  return "harmony";
}

static void
gdk_harmony_display_beep (GdkDisplay *display)
{
}

static void
gdk_harmony_display_sync (GdkDisplay *display)
{
}

static void
gdk_harmony_display_flush (GdkDisplay *display)
{
}

static void
gdk_harmony_display_queue_events (GdkDisplay *display)
{
}

static gulong
gdk_harmony_display_get_next_serial (GdkDisplay *display)
{
  GdkHarmonyDisplay *self = GDK_HARMONY_DISPLAY (display);

  return ++self->next_serial;
}

static void
gdk_harmony_display_notify_startup_complete (GdkDisplay *display,
                                             const char *startup_notification_id)
{
}

static GdkKeymap *
gdk_harmony_display_get_keymap (GdkDisplay *display)
{
  GdkHarmonyDisplay *self = GDK_HARMONY_DISPLAY (display);

  return self->keymap;
}

static GdkSeat *
gdk_harmony_display_get_default_seat (GdkDisplay *display)
{
  GdkHarmonyDisplay *self = GDK_HARMONY_DISPLAY (display);

  return self->seat;
}

static GListModel *
gdk_harmony_display_get_monitors (GdkDisplay *display)
{
  GdkHarmonyDisplay *self = GDK_HARMONY_DISPLAY (display);

  return G_LIST_MODEL (self->monitors);
}

static gboolean
gdk_harmony_display_get_setting (GdkDisplay *display,
                                 const char *name,
                                 GValue *value)
{
  if (g_strcmp0 (name, "gtk-double-click-time") == 0)
    {
      g_value_set_int (value, 400);
      return TRUE;
    }

  if (g_strcmp0 (name, "gtk-dnd-drag-threshold") == 0)
    {
      g_value_set_int (value, 8);
      return TRUE;
    }

  return FALSE;
}

static GdkGLContext *
gdk_harmony_display_init_gl (GdkDisplay *display,
                             GError **error)
{
  if (g_getenv ("GDK_HARMONY_DISABLE_GL") != NULL)
    {
      g_set_error_literal (error, GDK_GL_ERROR, GDK_GL_ERROR_NOT_AVAILABLE,
                           "GL support disabled via GDK_HARMONY_DISABLE_GL");
      return NULL;
    }

  return g_object_new (GDK_TYPE_HARMONY_GL_CONTEXT,
                       "display", display,
                       NULL);
}

void
_gdk_harmony_display_deliver_event (GdkHarmonyDisplay *self,
                                    GdkEvent *event)
{
  GList *node = _gdk_event_queue_append (GDK_DISPLAY (self), event);

  _gdk_windowing_got_event (GDK_DISPLAY (self), node, event,
                            ++self->next_serial);
}

GdkHarmonySurface *
_gdk_harmony_display_surface_at (GdkHarmonyDisplay *self,
                                 double x,
                                 double y,
                                 double *local_x,
                                 double *local_y)
{
  GList *lists[] = { self->popups, self->toplevels };
  guint i;

  for (i = 0; i < G_N_ELEMENTS (lists); i++)
    {
      for (GList *l = lists[i]; l != NULL; l = l->next)
        {
          GdkSurface *surface = GDK_SURFACE (l->data);

          if (!GDK_SURFACE_IS_MAPPED (surface))
            continue;

          if (x >= surface->x && y >= surface->y &&
              x < surface->x + surface->width &&
              y < surface->y + surface->height)
            {
              if (local_x)
                *local_x = x - surface->x;
              if (local_y)
                *local_y = y - surface->y;
              return GDK_HARMONY_SURFACE (l->data);
            }
        }
    }

  return NULL;
}

void
_gdk_harmony_display_update_monitor (GdkHarmonyDisplay *self)
{
  GdkRectangle geometry;

  if (self->monitor == NULL)
    return;

  _gdk_harmony_monitor_update (self->monitor);
  if (self->width > 0 && self->height > 0)
    {
      geometry.x = 0;
      geometry.y = 0;
      geometry.width = self->width;
      geometry.height = self->height;
    }
  else
    gdk_monitor_get_geometry (GDK_MONITOR (self->monitor), &geometry);

  for (GList *l = self->toplevels; l != NULL; l = l->next)
    gdk_surface_request_layout (GDK_SURFACE (l->data));
}

static gboolean
gdk_harmony_display_present_idle (gpointer data)
{
  GdkHarmonyDisplay *self = data;

  self->present_idle = 0;
  _gdk_harmony_display_present (self);

  return G_SOURCE_REMOVE;
}

void
_gdk_harmony_display_schedule_present (GdkHarmonyDisplay *self)
{
  if (self == NULL)
    return;
  if (self->present_idle == 0 && self->native_window != NULL)
    self->present_idle = g_idle_add (gdk_harmony_display_present_idle, self);
}

static void
harmony_composite_surface (cairo_t *cr,
                           GdkHarmonySurface *surface,
                           double scale)
{
  GdkSurface *s = GDK_SURFACE (surface);
  cairo_surface_t *buffer = _gdk_harmony_surface_get_buffer (surface);

  if (buffer == NULL || !GDK_SURFACE_IS_MAPPED (s))
    return;
  if (s->width <= 0 || s->height <= 0)
    return;

  cairo_save (cr);
  cairo_set_source_surface (cr, buffer, s->x * scale, s->y * scale);
  cairo_rectangle (cr, s->x * scale, s->y * scale,
                   s->width * scale, s->height * scale);
  cairo_fill (cr);
  cairo_restore (cr);
}

static void
harmony_draw_surface_list (cairo_t *cr,
                           GdkHarmonyDisplay *self,
                           GList *list,
                           double scale)
{
  GList *l;

  /* Lists are most-recent-first; paint oldest first so the topmost window
   * ends up on top. */
  for (l = g_list_last (list); l != NULL; l = l->prev)
    harmony_composite_surface (cr, GDK_HARMONY_SURFACE (l->data), scale);
}

static void
harmony_flush_to_native_window (GdkHarmonyDisplay *self)
{
  OHNativeWindow *window = self->native_window;
  OHNativeWindowBuffer *window_buffer = NULL;
  OH_NativeBuffer *native_buffer = NULL;
  BufferHandle *handle;
  void *mapped = NULL;
  int acquire_fence_fd = -1;
  int rc;
  int width = self->buffer_width;
  int height = self->buffer_height;
  int stride;
  unsigned char *src_base;
  unsigned char *dst_base;
  int dst_stride;
  int max_rows, max_cols;

  if (window == NULL || self->screen == NULL || width <= 0 || height <= 0)
    return;

  rc = OH_NativeWindow_NativeWindowRequestBuffer (window, &window_buffer, &acquire_fence_fd);
  if (rc != 0 || window_buffer == NULL)
    {
      if (acquire_fence_fd >= 0)
        close (acquire_fence_fd);
      GDK_DISPLAY_DEBUG (GDK_DISPLAY (self), MISC,
                         "harmony: RequestBuffer failed: %d", rc);
      return;
    }

  if (acquire_fence_fd >= 0)
    {
      struct pollfd pfd = { .fd = acquire_fence_fd, .events = POLLIN, .revents = 0 };
      (void) poll (&pfd, 1, 30);
      close (acquire_fence_fd);
    }

  rc = OH_NativeBuffer_FromNativeWindowBuffer (window_buffer, &native_buffer);
  if (rc != 0 || native_buffer == NULL)
    {
      OH_NativeWindow_NativeWindowAbortBuffer (window, window_buffer);
      return;
    }

  rc = OH_NativeBuffer_Map (native_buffer, &mapped);
  if (rc != 0 || mapped == NULL)
    {
      OH_NativeWindow_NativeWindowAbortBuffer (window, window_buffer);
      return;
    }

  handle = OH_NativeWindow_GetBufferHandleFromNative (window_buffer);
  src_base = cairo_image_surface_get_data (self->screen);
  stride = cairo_image_surface_get_stride (self->screen);
  dst_base = mapped;
  dst_stride = (handle != NULL && handle->stride > 0) ? handle->stride : width * 4;

  max_rows = height;
  max_cols = width;
  if (handle != NULL)
    {
      if (handle->height > 0 && handle->height < max_rows)
        max_rows = handle->height;
      if (handle->width > 0 && handle->width < max_cols)
        max_cols = handle->width;
      if (handle->size > 0 && dst_stride > 0)
        {
          int rows = handle->size / dst_stride;
          if (rows > 0 && rows < max_rows)
            max_rows = rows;
        }
    }

  if (handle != NULL && handle->format == NATIVEBUFFER_PIXEL_FMT_BGRA_8888)
    {
      int copy_bytes = max_cols * 4;
      for (int row = 0; row < max_rows; row++)
        memcpy (dst_base + (gsize) row * dst_stride,
                src_base + (gsize) row * stride,
                copy_bytes);
    }
  else
    {
      for (int row = 0; row < max_rows; row++)
        {
          const unsigned char *s = src_base + (gsize) row * stride;
          unsigned char *d = dst_base + (gsize) row * dst_stride;

          for (int col = 0; col < max_cols; col++)
            {
              d[col * 4 + 0] = s[col * 4 + 2];
              d[col * 4 + 1] = s[col * 4 + 1];
              d[col * 4 + 2] = s[col * 4 + 0];
              d[col * 4 + 3] = s[col * 4 + 3];
            }
        }
    }

  OH_NativeBuffer_Unmap (native_buffer);
  {
    Region region;
    struct Rect rect = { 0, 0, (uint32_t) max_cols, (uint32_t) max_rows };

    region.rects = &rect;
    region.rectNumber = 1;
    rc = OH_NativeWindow_NativeWindowFlushBuffer (window, window_buffer, -1, region);
    if (rc != 0)
      GDK_DISPLAY_DEBUG (GDK_DISPLAY (self), MISC,
                         "harmony: FlushBuffer failed: %d", rc);
  }
}

void
_gdk_harmony_display_present (GdkHarmonyDisplay *self)
{
  int width, height;
  double scale;
  cairo_t *cr;

  if (self == NULL || self->native_window == NULL)
    return;
  if (self->width <= 0 || self->height <= 0)
    return;
  if (self->presenting)
    return;

  self->presenting = TRUE;

  scale = self->scale > 0 ? self->scale : 1.0;
  width = MAX (1, (int) lround (self->width * scale));
  height = MAX (1, (int) lround (self->height * scale));

  if (self->screen == NULL ||
      self->buffer_width != width ||
      self->buffer_height != height)
    {
      g_clear_pointer (&self->screen, cairo_surface_destroy);
      self->screen = cairo_image_surface_create (CAIRO_FORMAT_ARGB32, width, height);
      self->buffer_width = width;
      self->buffer_height = height;

      OH_NativeWindow_NativeWindowHandleOpt (self->native_window,
                                             SET_BUFFER_GEOMETRY, width, height);
      OH_NativeWindow_NativeWindowHandleOpt (self->native_window,
                                             SET_FORMAT, NATIVEBUFFER_PIXEL_FMT_BGRA_8888);
      OH_NativeWindow_NativeWindowHandleOpt (self->native_window,
                                             SET_USAGE,
                                             (uint64_t) (NATIVEBUFFER_USAGE_CPU_READ |
                                                         NATIVEBUFFER_USAGE_CPU_WRITE |
                                                         NATIVEBUFFER_USAGE_MEM_DMA));
    }

  cr = cairo_create (self->screen);
  cairo_set_operator (cr, CAIRO_OPERATOR_SOURCE);
  cairo_set_source_rgba (cr, 0.0, 0.0, 0.0, 1.0);
  cairo_paint (cr);
  cairo_set_operator (cr, CAIRO_OPERATOR_OVER);

  harmony_draw_surface_list (cr, self, self->toplevels, scale);
  harmony_draw_surface_list (cr, self, self->popups, scale);

  cairo_destroy (cr);
  cairo_surface_flush (self->screen);

  harmony_flush_to_native_window (self);

  self->presenting = FALSE;
}

void
_gdk_harmony_display_window_changed (GdkHarmonyDisplay *self)
{
  self->buffer_width = 0;
  self->buffer_height = 0;
  g_clear_pointer (&self->screen, cairo_surface_destroy);
  _gdk_harmony_display_schedule_present (self);
}

static void
gdk_harmony_display_finalize (GObject *object)
{
  GdkHarmonyDisplay *self = GDK_HARMONY_DISPLAY (object);

  g_clear_handle_id (&self->present_idle, g_source_remove);
  g_clear_pointer (&self->screen, cairo_surface_destroy);
  g_clear_object (&self->seat);
  g_clear_object (&self->monitors);
  g_clear_object (&self->keymap);
  g_list_free (self->toplevels);
  g_list_free (self->popups);

  if (the_display == self)
    the_display = NULL;

  G_OBJECT_CLASS (gdk_harmony_display_parent_class)->finalize (object);
}

static void
gdk_harmony_display_class_init (GdkHarmonyDisplayClass *klass)
{
  GObjectClass *object_class = G_OBJECT_CLASS (klass);
  GdkDisplayClass *display_class = GDK_DISPLAY_CLASS (klass);

  object_class->finalize = gdk_harmony_display_finalize;

  display_class->toplevel_type = GDK_TYPE_HARMONY_TOPLEVEL;
  display_class->popup_type = GDK_TYPE_HARMONY_POPUP;
  display_class->cairo_context_type = GDK_TYPE_HARMONY_CAIRO_CONTEXT;
  display_class->vk_context_type = G_TYPE_NONE;
  display_class->vk_extension_name = NULL;

  display_class->get_name = gdk_harmony_display_get_name;
  display_class->beep = gdk_harmony_display_beep;
  display_class->sync = gdk_harmony_display_sync;
  display_class->flush = gdk_harmony_display_flush;
  display_class->queue_events = gdk_harmony_display_queue_events;
  display_class->get_next_serial = gdk_harmony_display_get_next_serial;
  display_class->notify_startup_complete = gdk_harmony_display_notify_startup_complete;
  display_class->get_keymap = gdk_harmony_display_get_keymap;
  display_class->get_default_seat = gdk_harmony_display_get_default_seat;
  display_class->get_monitors = gdk_harmony_display_get_monitors;
  display_class->get_setting = gdk_harmony_display_get_setting;
  display_class->init_gl = gdk_harmony_display_init_gl;
}

static void
gdk_harmony_display_init (GdkHarmonyDisplay *self)
{
  self->monitors = g_list_store_new (GDK_TYPE_MONITOR);
  self->scale = 1.0;
}

GdkDisplay *
_gdk_harmony_display_open (const char *display_name)
{
  GdkHarmonyDisplay *self;

  if (the_display != NULL)
    return g_object_ref (GDK_DISPLAY (the_display));

  self = g_object_new (GDK_TYPE_HARMONY_DISPLAY, NULL);
  the_display = self;

  gdk_harmony_display_attach_event_source (self);

  self->keymap = g_object_new (GDK_TYPE_HARMONY_KEYMAP,
                               "display", self,
                               NULL);
  self->monitor = _gdk_harmony_monitor_new (GDK_DISPLAY (self));
  g_list_store_append (self->monitors, self->monitor);
  g_object_unref (self->monitor);

  self->seat = GDK_SEAT (_gdk_harmony_seat_new (GDK_DISPLAY (self)));
  self->core_pointer = gdk_seat_get_pointer (self->seat);
  self->core_keyboard = gdk_seat_get_keyboard (self->seat);
  self->core_touchscreen = GDK_HARMONY_SEAT (self->seat)->logical_touchscreen;
  gdk_display_add_seat (GDK_DISPLAY (self), self->seat);

  GDK_DISPLAY (self)->clipboard = _gdk_harmony_clipboard_new (GDK_DISPLAY (self));

  g_signal_emit_by_name (self, "opened");

  return GDK_DISPLAY (self);
}

/* -------------------------------------------------------------------------
 * Public bridge API
 * ------------------------------------------------------------------------- */

static void
gdk_harmony_display_set_native_window_sync (GdkHarmonyDisplay *display,
                                            gpointer native_window)
{
  if (display->native_window == native_window)
    return;

  display->native_window = native_window;  _gdk_harmony_display_window_changed (display);
}

typedef struct
{
  GdkHarmonyDisplay *display;
  gpointer native_window;
} HarmonyWindowInvoke;

static gboolean
harmony_invoke_set_native_window (gpointer data)
{
  HarmonyWindowInvoke *invoke = data;

  gdk_harmony_display_set_native_window_sync (invoke->display, invoke->native_window);
  g_free (invoke);
  return G_SOURCE_REMOVE;
}

void
gdk_harmony_display_set_native_window (GdkHarmonyDisplay *display,
                                       gpointer native_window)
{
  g_return_if_fail (GDK_IS_HARMONY_DISPLAY (display));

  if (g_main_context_is_owner (g_main_context_default ()))
    {
      gdk_harmony_display_set_native_window_sync (display, native_window);
    }
  else
    {
      HarmonyWindowInvoke *invoke = g_new0 (HarmonyWindowInvoke, 1);
      invoke->display = display;
      invoke->native_window = native_window;
      g_main_context_invoke (NULL, harmony_invoke_set_native_window, invoke);
    }
}

static void
gdk_harmony_display_notify_resize_sync (GdkHarmonyDisplay *display,
                                        int width,
                                        int height,
                                        double scale)
{
  if (width <= 0 || height <= 0)
    return;
  if (scale <= 0)
    scale = 1.0;

  if (display->width == width && display->height == height &&
      fabs (display->scale - scale) < 0.0001)
    return;

  display->width = width;
  display->height = height;
  display->scale = scale;
  _gdk_harmony_display_update_monitor (display);
  _gdk_harmony_display_window_changed (display);
}

typedef struct
{
  GdkHarmonyDisplay *display;
  int width;
  int height;
  double scale;
} HarmonyResizeInvoke;

static gboolean
harmony_invoke_notify_resize (gpointer data)
{
  HarmonyResizeInvoke *invoke = data;

  gdk_harmony_display_notify_resize_sync (invoke->display,
                                          invoke->width, invoke->height, invoke->scale);
  g_free (invoke);
  return G_SOURCE_REMOVE;
}

void
gdk_harmony_display_notify_resize (GdkHarmonyDisplay *display,
                                   int width,
                                   int height,
                                   double scale)
{
  g_return_if_fail (GDK_IS_HARMONY_DISPLAY (display));

  if (g_main_context_is_owner (g_main_context_default ()))
    {
      gdk_harmony_display_notify_resize_sync (display, width, height, scale);
    }
  else
    {
      HarmonyResizeInvoke *invoke = g_new0 (HarmonyResizeInvoke, 1);
      invoke->display = display;
      invoke->width = width;
      invoke->height = height;
      invoke->scale = scale;
      g_main_context_invoke (NULL, harmony_invoke_notify_resize, invoke);
    }
}

typedef struct
{
  GdkHarmonyDisplay *display;
  GdkHarmonyTouchPhase phase;
  int sequence_id;
  double x;
  double y;
  guint32 time;
} HarmonyTouchInvoke;

static gboolean
harmony_invoke_touch (gpointer data)
{
  HarmonyTouchInvoke *invoke = data;
  GdkEventType type;

  switch (invoke->phase)
    {
    case GDK_HARMONY_TOUCH_BEGIN: type = GDK_TOUCH_BEGIN; break;
    case GDK_HARMONY_TOUCH_UPDATE: type = GDK_TOUCH_UPDATE; break;
    case GDK_HARMONY_TOUCH_END: type = GDK_TOUCH_END; break;
    case GDK_HARMONY_TOUCH_CANCEL:
    default: type = GDK_TOUCH_CANCEL; break;
    }

  _gdk_harmony_events_deliver_touch (type, invoke->sequence_id,
                                     invoke->x, invoke->y,
                                     invoke->time ? invoke->time : (guint32) (g_get_monotonic_time () / 1000));
  g_free (invoke);

  return G_SOURCE_REMOVE;
}

void
gdk_harmony_display_inject_touch (GdkHarmonyDisplay *display,
                                  GdkHarmonyTouchPhase phase,
                                  int sequence_id,
                                  double x,
                                  double y,
                                  guint32 time_ms)
{
  HarmonyTouchInvoke *invoke;

  g_return_if_fail (GDK_IS_HARMONY_DISPLAY (display));

  invoke = g_new0 (HarmonyTouchInvoke, 1);
  invoke->display = display;
  invoke->phase = phase;
  invoke->sequence_id = sequence_id;
  invoke->x = x;
  invoke->y = y;
  invoke->time = time_ms;

  g_main_context_invoke (NULL, harmony_invoke_touch, invoke);
}

typedef struct
{
  GdkHarmonyDisplay *display;
  GdkHarmonyPointerPhase phase;
  guint button;
  double x;
  double y;
  guint32 time;
} HarmonyPointerInvoke;

static gboolean
harmony_invoke_pointer (gpointer data)
{
  HarmonyPointerInvoke *invoke = data;
  guint32 time = invoke->time ? invoke->time : (guint32) (g_get_monotonic_time () / 1000);

  switch (invoke->phase)
    {
    case GDK_HARMONY_POINTER_MOTION:
    case GDK_HARMONY_POINTER_ENTER:
      _gdk_harmony_events_deliver_motion (invoke->x, invoke->y, time);
      break;
    case GDK_HARMONY_POINTER_LEAVE:
      _gdk_harmony_events_deliver_motion (-1, -1, time);
      break;
    case GDK_HARMONY_POINTER_BUTTON_PRESS:
      _gdk_harmony_events_deliver_button (GDK_BUTTON_PRESS, invoke->button,
                                          invoke->x, invoke->y, time);
      break;
    case GDK_HARMONY_POINTER_BUTTON_RELEASE:
      _gdk_harmony_events_deliver_button (GDK_BUTTON_RELEASE, invoke->button,
                                          invoke->x, invoke->y, time);
      break;
    default:
      break;
    }

  g_free (invoke);
  return G_SOURCE_REMOVE;
}

void
gdk_harmony_display_inject_pointer (GdkHarmonyDisplay *display,
                                    GdkHarmonyPointerPhase phase,
                                    guint button,
                                    double x,
                                    double y,
                                    guint32 time_ms)
{
  HarmonyPointerInvoke *invoke;

  g_return_if_fail (GDK_IS_HARMONY_DISPLAY (display));

  invoke = g_new0 (HarmonyPointerInvoke, 1);
  invoke->display = display;
  invoke->phase = phase;
  invoke->button = button;
  invoke->x = x;
  invoke->y = y;
  invoke->time = time_ms;

  g_main_context_invoke (NULL, harmony_invoke_pointer, invoke);
}

typedef struct
{
  GdkHarmonyDisplay *display;
  double dx;
  double dy;
  double x;
  double y;
  guint32 time;
} HarmonyScrollInvoke;

static gboolean
harmony_invoke_scroll (gpointer data)
{
  HarmonyScrollInvoke *invoke = data;
  guint32 time = invoke->time ? invoke->time : (guint32) (g_get_monotonic_time () / 1000);

  _gdk_harmony_events_deliver_scroll (invoke->dx, invoke->dy,
                                      invoke->x, invoke->y, time);
  g_free (invoke);
  return G_SOURCE_REMOVE;
}

void
gdk_harmony_display_inject_scroll (GdkHarmonyDisplay *display,
                                   double dx,
                                   double dy,
                                   double x,
                                   double y,
                                   guint32 time_ms)
{
  HarmonyScrollInvoke *invoke;

  g_return_if_fail (GDK_IS_HARMONY_DISPLAY (display));

  invoke = g_new0 (HarmonyScrollInvoke, 1);
  invoke->display = display;
  invoke->dx = dx;
  invoke->dy = dy;
  invoke->x = x;
  invoke->y = y;
  invoke->time = time_ms;

  g_main_context_invoke (NULL, harmony_invoke_scroll, invoke);
}

typedef struct
{
  GdkHarmonyDisplay *display;
  gboolean press;
  guint keycode;
  guint32 time;
} HarmonyKeyInvoke;

static gboolean
harmony_invoke_key (gpointer data)
{
  HarmonyKeyInvoke *invoke = data;

  _gdk_harmony_events_deliver_key (invoke->press, invoke->keycode, invoke->time);
  g_free (invoke);
  return G_SOURCE_REMOVE;
}

void
gdk_harmony_display_inject_key (GdkHarmonyDisplay *display,
                                gboolean press,
                                guint keycode,
                                guint32 time_ms)
{
  HarmonyKeyInvoke *invoke;

  g_return_if_fail (GDK_IS_HARMONY_DISPLAY (display));

  invoke = g_new0 (HarmonyKeyInvoke, 1);
  invoke->display = display;
  invoke->press = press;
  invoke->keycode = keycode;
  invoke->time = time_ms;

  g_main_context_invoke (NULL, harmony_invoke_key, invoke);
}

void
gdk_harmony_display_set_clipboard_text (GdkHarmonyDisplay *display,
                                        const char *text)
{
  GdkHarmonyClipboard *clipboard;

  g_return_if_fail (GDK_IS_HARMONY_DISPLAY (display));
  g_return_if_fail (GDK_IS_HARMONY_CLIPBOARD (GDK_DISPLAY (display)->clipboard));

  clipboard = GDK_HARMONY_CLIPBOARD (GDK_DISPLAY (display)->clipboard);
  g_free (clipboard->text);
  clipboard->text = g_strdup (text);

  if (text != NULL)
    gdk_clipboard_set_text (GDK_DISPLAY (display)->clipboard, text);
}

char *
gdk_harmony_display_get_clipboard_text (GdkHarmonyDisplay *display)
{
  GdkHarmonyClipboard *clipboard;

  g_return_val_if_fail (GDK_IS_HARMONY_DISPLAY (display), NULL);
  g_return_val_if_fail (GDK_IS_HARMONY_CLIPBOARD (GDK_DISPLAY (display)->clipboard), NULL);

  clipboard = GDK_HARMONY_CLIPBOARD (GDK_DISPLAY (display)->clipboard);

  return g_strdup (clipboard->text);
}