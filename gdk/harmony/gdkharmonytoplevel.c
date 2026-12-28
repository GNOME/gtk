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

#include "gdktoplevelprivate.h"
#include "gdktoplevelsizeprivate.h"

#include "gdkharmonydisplay-private.h"
#include "gdkharmonysurface-private.h"

struct _GdkHarmonyToplevel
{
  GdkHarmonySurface parent_instance;

  GdkToplevelLayout *layout;
  char *title;
};

struct _GdkHarmonyToplevelClass
{
  GdkHarmonySurfaceClass parent_class;
};

enum
{
  HARMONY_TOPLEVEL_N_PROPERTIES = 1, /* GDK toplevel properties start at 1 */
};

static void gdk_harmony_toplevel_iface_init (GdkToplevelInterface *iface);

G_DEFINE_TYPE_WITH_CODE (GdkHarmonyToplevel, gdk_harmony_toplevel, GDK_TYPE_HARMONY_SURFACE,
                         G_IMPLEMENT_INTERFACE (GDK_TYPE_TOPLEVEL, gdk_harmony_toplevel_iface_init))

/* There is no window manager on the native window: the primary toplevel is
 * maximized to the size of the native window, while transient dialogs get
 * GTK's preferred size (clamped to the window) and are centered. */
static void
gdk_harmony_toplevel_configure (GdkHarmonyToplevel *self)
{
  GdkSurface *surface = GDK_SURFACE (self);
  GdkHarmonyDisplay *display = GDK_HARMONY_DISPLAY (gdk_surface_get_display (surface));
  GdkRectangle bounds;
  GdkToplevelSize size;
  gboolean is_dialog;
  int win_x;
  int win_y;
  int win_w;
  int win_h;

  bounds.width = display->width;
  bounds.height = display->height;
  bounds.x = 0;
  bounds.y = 0;
  if (bounds.width <= 0 || bounds.height <= 0)
    return;

  is_dialog = (surface->transient_for != NULL);

  if (!is_dialog && (surface->state & GDK_TOPLEVEL_STATE_MAXIMIZED) == 0)
    gdk_synthesize_surface_state (surface, 0, GDK_TOPLEVEL_STATE_MAXIMIZED);

  gdk_toplevel_size_init (&size, bounds.width, bounds.height);
  gdk_toplevel_notify_compute_size (GDK_TOPLEVEL (self), &size);

  if (!is_dialog)
    {
      win_w = bounds.width;
      win_h = bounds.height;
      win_x = bounds.x;
      win_y = bounds.y;
    }
  else
    {
      win_w = size.width > 0 ? MIN (size.width, bounds.width) : bounds.width;
      win_h = size.height > 0 ? MIN (size.height, bounds.height) : bounds.height;
      win_x = bounds.x + (bounds.width - win_w) / 2;
      win_y = bounds.y + (bounds.height - win_h) / 2;
    }

  GDK_DISPLAY_DEBUG (GDK_DISPLAY (display), MISC,
                     "harmony: configuring toplevel %p to %dx%d at %d,%d (dialog=%d)",
                     self, win_w, win_h, win_x, win_y, is_dialog);

  _gdk_harmony_surface_apply_frame (GDK_HARMONY_SURFACE (self),
                                    win_x, win_y, win_w, win_h);
}

static void
gdk_harmony_toplevel_present (GdkToplevel *toplevel,
                              GdkToplevelLayout *layout)
{
  GdkHarmonyToplevel *self = GDK_HARMONY_TOPLEVEL (toplevel);
  GdkSurface *surface = GDK_SURFACE (self);
  GdkHarmonyDisplay *display = GDK_HARMONY_DISPLAY (gdk_surface_get_display (surface));

  if (layout != self->layout)
    {
      g_clear_pointer (&self->layout, gdk_toplevel_layout_unref);
      self->layout = gdk_toplevel_layout_copy (layout);
    }

  if (g_list_find (display->toplevels, self) == NULL)
    display->toplevels = g_list_prepend (display->toplevels, self);

  gdk_surface_set_is_mapped (surface, TRUE);
  gdk_harmony_toplevel_configure (self);
  _gdk_harmony_display_schedule_present (display);
}

static void
gdk_harmony_toplevel_focus (GdkToplevel *toplevel,
                            guint32 timestamp)
{
  GdkSurface *surface = GDK_SURFACE (toplevel);

  gdk_synthesize_surface_state (surface,
                                GDK_TOPLEVEL_STATE_FOCUSED,
                                GDK_TOPLEVEL_STATE_FOCUSED);
}

static gboolean
gdk_harmony_toplevel_minimize (GdkToplevel *toplevel)
{
  return FALSE;
}

static gboolean
gdk_harmony_toplevel_lower (GdkToplevel *toplevel)
{
  return FALSE;
}

static void
gdk_harmony_toplevel_begin_resize (GdkToplevel *toplevel,
                                   GdkSurfaceEdge edge,
                                   GdkDevice *device,
                                   int button,
                                   double x,
                                   double y,
                                   guint32 timestamp)
{
}

static void
gdk_harmony_toplevel_begin_move (GdkToplevel *toplevel,
                                 GdkDevice *device,
                                 int button,
                                 double x,
                                 double y,
                                 guint32 timestamp)
{
}

static void
gdk_harmony_toplevel_iface_init (GdkToplevelInterface *iface)
{
  iface->present = gdk_harmony_toplevel_present;
  iface->focus = gdk_harmony_toplevel_focus;
  iface->minimize = gdk_harmony_toplevel_minimize;
  iface->lower = gdk_harmony_toplevel_lower;
  iface->begin_resize = gdk_harmony_toplevel_begin_resize;
  iface->begin_move = gdk_harmony_toplevel_begin_move;
}

static void
gdk_harmony_toplevel_finalize (GObject *object)
{
  GdkHarmonyToplevel *self = GDK_HARMONY_TOPLEVEL (object);

  g_clear_pointer (&self->layout, gdk_toplevel_layout_unref);
  g_clear_pointer (&self->title, g_free);

  G_OBJECT_CLASS (gdk_harmony_toplevel_parent_class)->finalize (object);
}

static void
gdk_harmony_toplevel_get_property (GObject *object,
                                   guint prop_id,
                                   GValue *value,
                                   GParamSpec *pspec)
{
  GdkHarmonyToplevel *self = GDK_HARMONY_TOPLEVEL (object);
  GdkSurface *surface = GDK_SURFACE (self);

  switch (prop_id)
    {
    case HARMONY_TOPLEVEL_N_PROPERTIES + GDK_TOPLEVEL_PROP_STATE:
      g_value_set_flags (value, surface->state);
      break;

    case HARMONY_TOPLEVEL_N_PROPERTIES + GDK_TOPLEVEL_PROP_TITLE:
      g_value_set_string (value, self->title);
      break;

    case HARMONY_TOPLEVEL_N_PROPERTIES + GDK_TOPLEVEL_PROP_STARTUP_ID:
      g_value_set_string (value, "");
      break;

    case HARMONY_TOPLEVEL_N_PROPERTIES + GDK_TOPLEVEL_PROP_TRANSIENT_FOR:
      g_value_set_object (value, surface->transient_for);
      break;

    case HARMONY_TOPLEVEL_N_PROPERTIES + GDK_TOPLEVEL_PROP_MODAL:
      g_value_set_boolean (value, surface->modal_hint);
      break;

    case HARMONY_TOPLEVEL_N_PROPERTIES + GDK_TOPLEVEL_PROP_ICON_LIST:
      g_value_set_pointer (value, NULL);
      break;

    case HARMONY_TOPLEVEL_N_PROPERTIES + GDK_TOPLEVEL_PROP_DECORATED:
      g_value_set_boolean (value, FALSE);
      break;

    case HARMONY_TOPLEVEL_N_PROPERTIES + GDK_TOPLEVEL_PROP_DELETABLE:
      g_value_set_boolean (value, FALSE);
      break;

    case HARMONY_TOPLEVEL_N_PROPERTIES + GDK_TOPLEVEL_PROP_FULLSCREEN_MODE:
      g_value_set_enum (value, surface->fullscreen_mode);
      break;

    case HARMONY_TOPLEVEL_N_PROPERTIES + GDK_TOPLEVEL_PROP_SHORTCUTS_INHIBITED:
      g_value_set_boolean (value, FALSE);
      break;

    case HARMONY_TOPLEVEL_N_PROPERTIES + GDK_TOPLEVEL_PROP_CAPABILITIES:
      g_value_set_flags (value, 0);
      break;

    case HARMONY_TOPLEVEL_N_PROPERTIES + GDK_TOPLEVEL_PROP_GRAVITY:
      g_value_set_enum (value, GDK_GRAVITY_NORTH_WEST);
      break;

    default:
      G_OBJECT_WARN_INVALID_PROPERTY_ID (object, prop_id, pspec);
      break;
    }
}

static void
gdk_harmony_toplevel_set_property (GObject *object,
                                   guint prop_id,
                                   const GValue *value,
                                   GParamSpec *pspec)
{
  GdkHarmonyToplevel *self = GDK_HARMONY_TOPLEVEL (object);
  GdkSurface *surface = GDK_SURFACE (self);

  switch (prop_id)
    {
    case HARMONY_TOPLEVEL_N_PROPERTIES + GDK_TOPLEVEL_PROP_TITLE:
      g_clear_pointer (&self->title, g_free);
      self->title = g_value_dup_string (value);
      g_object_notify_by_pspec (G_OBJECT (surface), pspec);
      break;

    case HARMONY_TOPLEVEL_N_PROPERTIES + GDK_TOPLEVEL_PROP_STARTUP_ID:
    case HARMONY_TOPLEVEL_N_PROPERTIES + GDK_TOPLEVEL_PROP_ICON_LIST:
    case HARMONY_TOPLEVEL_N_PROPERTIES + GDK_TOPLEVEL_PROP_DECORATED:
    case HARMONY_TOPLEVEL_N_PROPERTIES + GDK_TOPLEVEL_PROP_DELETABLE:
    case HARMONY_TOPLEVEL_N_PROPERTIES + GDK_TOPLEVEL_PROP_SHORTCUTS_INHIBITED:
    case HARMONY_TOPLEVEL_N_PROPERTIES + GDK_TOPLEVEL_PROP_GRAVITY:
      break;

    case HARMONY_TOPLEVEL_N_PROPERTIES + GDK_TOPLEVEL_PROP_TRANSIENT_FOR:
      g_clear_object (&surface->transient_for);
      surface->transient_for = g_value_dup_object (value);
      g_object_notify_by_pspec (G_OBJECT (surface), pspec);
      break;

    case HARMONY_TOPLEVEL_N_PROPERTIES + GDK_TOPLEVEL_PROP_MODAL:
      surface->modal_hint = g_value_get_boolean (value);
      g_object_notify_by_pspec (G_OBJECT (surface), pspec);
      break;

    case HARMONY_TOPLEVEL_N_PROPERTIES + GDK_TOPLEVEL_PROP_FULLSCREEN_MODE:
      surface->fullscreen_mode = g_value_get_enum (value);
      g_object_notify_by_pspec (G_OBJECT (surface), pspec);
      break;

    default:
      G_OBJECT_WARN_INVALID_PROPERTY_ID (object, prop_id, pspec);
      break;
    }
}

static gboolean
gdk_harmony_toplevel_compute_size (GdkSurface *surface)
{
  gdk_harmony_toplevel_configure (GDK_HARMONY_TOPLEVEL (surface));

  return GDK_SURFACE_CLASS (gdk_harmony_toplevel_parent_class)->compute_size (surface);
}

static void
gdk_harmony_toplevel_class_init (GdkHarmonyToplevelClass *klass)
{
  GObjectClass *object_class = G_OBJECT_CLASS (klass);
  GdkSurfaceClass *surface_class = GDK_SURFACE_CLASS (klass);

  object_class->finalize = gdk_harmony_toplevel_finalize;
  object_class->get_property = gdk_harmony_toplevel_get_property;
  object_class->set_property = gdk_harmony_toplevel_set_property;

  surface_class->compute_size = gdk_harmony_toplevel_compute_size;

  gdk_toplevel_install_properties (object_class, HARMONY_TOPLEVEL_N_PROPERTIES);
}

static void
gdk_harmony_toplevel_init (GdkHarmonyToplevel *self)
{
}