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

#include "gdkpopupprivate.h"

#include "gdkharmonydisplay-private.h"
#include "gdkharmonysurface-private.h"

struct _GdkHarmonyPopup
{
  GdkHarmonySurface parent_instance;
};

struct _GdkHarmonyPopupClass
{
  GdkHarmonySurfaceClass parent_class;
};

enum
{
  HARMONY_POPUP_N_PROPERTIES = 1, /* GDK popup properties start at 1 */
};

static void gdk_harmony_popup_iface_init (GdkPopupInterface *iface);

G_DEFINE_TYPE_WITH_CODE (GdkHarmonyPopup, gdk_harmony_popup, GDK_TYPE_HARMONY_SURFACE,
                         G_IMPLEMENT_INTERFACE (GDK_TYPE_POPUP, gdk_harmony_popup_iface_init))

static gboolean
gdk_harmony_popup_present (GdkPopup *popup,
                           int width,
                           int height,
                           GdkPopupLayout *layout)
{
  GdkHarmonySurface *surface_impl = GDK_HARMONY_SURFACE (popup);
  GdkSurface *surface = GDK_SURFACE (popup);
  GdkHarmonyDisplay *display = GDK_HARMONY_DISPLAY (gdk_surface_get_display (surface));
  GdkRectangle bounds;
  GdkRectangle final_rect;
  int root_x;
  int root_y;

  gdk_monitor_get_geometry (GDK_MONITOR (display->monitor), &bounds);

  gdk_surface_layout_popup_helper (surface,
                                   width, height,
                                   0, 0, 0, 0,
                                   GDK_MONITOR (display->monitor),
                                   &bounds,
                                   layout,
                                   GDK_SURFACE_LAYOUT_POPUP_HELPER_DEFAULT,
                                   &final_rect);

  /* Popup coordinates from the helper are relative to the parent. */
  root_x = final_rect.x;
  root_y = final_rect.y;
  if (surface->parent != NULL)
    {
      root_x += surface->parent->x;
      root_y += surface->parent->y;
    }

  if (g_list_find (display->popups, surface_impl) == NULL)
    display->popups = g_list_prepend (display->popups, surface_impl);

  gdk_surface_set_is_mapped (surface, TRUE);
  _gdk_harmony_surface_apply_frame (surface_impl,
                                    root_x, root_y,
                                    final_rect.width, final_rect.height);
  _gdk_harmony_display_schedule_present (display);

  return TRUE;
}

static GdkGravity
gdk_harmony_popup_get_surface_anchor (GdkPopup *popup)
{
  return GDK_SURFACE (popup)->popup.surface_anchor;
}

static GdkGravity
gdk_harmony_popup_get_rect_anchor (GdkPopup *popup)
{
  return GDK_SURFACE (popup)->popup.rect_anchor;
}

static int
gdk_harmony_popup_get_position_x (GdkPopup *popup)
{
  GdkSurface *surface = GDK_SURFACE (popup);

  return surface->x - (surface->parent != NULL ? surface->parent->x : 0);
}

static int
gdk_harmony_popup_get_position_y (GdkPopup *popup)
{
  GdkSurface *surface = GDK_SURFACE (popup);

  return surface->y - (surface->parent != NULL ? surface->parent->y : 0);
}

static void
gdk_harmony_popup_iface_init (GdkPopupInterface *iface)
{
  iface->present = gdk_harmony_popup_present;
  iface->get_surface_anchor = gdk_harmony_popup_get_surface_anchor;
  iface->get_rect_anchor = gdk_harmony_popup_get_rect_anchor;
  iface->get_position_x = gdk_harmony_popup_get_position_x;
  iface->get_position_y = gdk_harmony_popup_get_position_y;
}

static void
gdk_harmony_popup_get_property (GObject *object,
                                guint prop_id,
                                GValue *value,
                                GParamSpec *pspec)
{
  GdkSurface *surface = GDK_SURFACE (object);

  switch (prop_id)
    {
    case HARMONY_POPUP_N_PROPERTIES + GDK_POPUP_PROP_PARENT:
      g_value_set_object (value, surface->parent);
      break;

    case HARMONY_POPUP_N_PROPERTIES + GDK_POPUP_PROP_AUTOHIDE:
      g_value_set_boolean (value, surface->autohide);
      break;

    default:
      G_OBJECT_WARN_INVALID_PROPERTY_ID (object, prop_id, pspec);
      break;
    }
}

static void
gdk_harmony_popup_set_property (GObject *object,
                                guint prop_id,
                                const GValue *value,
                                GParamSpec *pspec)
{
  GdkSurface *surface = GDK_SURFACE (object);

  switch (prop_id)
    {
    case HARMONY_POPUP_N_PROPERTIES + GDK_POPUP_PROP_PARENT:
      surface->parent = g_value_dup_object (value);
      if (surface->parent != NULL)
        surface->parent->children = g_list_prepend (surface->parent->children, surface);
      break;

    case HARMONY_POPUP_N_PROPERTIES + GDK_POPUP_PROP_AUTOHIDE:
      surface->autohide = g_value_get_boolean (value);
      break;

    default:
      G_OBJECT_WARN_INVALID_PROPERTY_ID (object, prop_id, pspec);
      break;
    }
}

static void
gdk_harmony_popup_class_init (GdkHarmonyPopupClass *klass)
{
  GObjectClass *object_class = G_OBJECT_CLASS (klass);

  object_class->get_property = gdk_harmony_popup_get_property;
  object_class->set_property = gdk_harmony_popup_set_property;

  gdk_popup_install_properties (object_class, HARMONY_POPUP_N_PROPERTIES);
}

static void
gdk_harmony_popup_init (GdkHarmonyPopup *self)
{
}