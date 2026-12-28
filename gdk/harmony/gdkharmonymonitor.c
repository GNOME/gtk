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

#include "gdkharmonydisplay-private.h"
#include "gdkharmonymonitor-private.h"

G_DEFINE_TYPE (GdkHarmonyMonitor, gdk_harmony_monitor, GDK_TYPE_MONITOR)

static void
gdk_harmony_monitor_class_init (GdkHarmonyMonitorClass *klass)
{
}

static void
gdk_harmony_monitor_init (GdkHarmonyMonitor *self)
{
}

void
_gdk_harmony_monitor_update (GdkHarmonyMonitor *self)
{
  GdkHarmonyDisplay *display = gdk_harmony_display_get_instance ();
  int width = 0;
  int height = 0;
  double scale = 1.0;

  if (display != NULL)
    {
      width = display->width;
      height = display->height;
      scale = display->scale;
    }

  gdk_monitor_set_geometry (GDK_MONITOR (self),
                            &(GdkRectangle) { 0, 0, MAX (width, 1), MAX (height, 1) });
  gdk_monitor_set_scale (GDK_MONITOR (self), scale > 0 ? scale : 1.0);
  gdk_monitor_set_refresh_rate (GDK_MONITOR (self), 60000);
  gdk_monitor_set_connector (GDK_MONITOR (self), "harmony-0");
  gdk_monitor_set_model (GDK_MONITOR (self), "harmony display");
  gdk_monitor_set_manufacturer (GDK_MONITOR (self), "harmony");
  gdk_monitor_set_subpixel_layout (GDK_MONITOR (self), GDK_SUBPIXEL_LAYOUT_NONE);
}

GdkHarmonyMonitor *
_gdk_harmony_monitor_new (GdkDisplay *display)
{
  GdkHarmonyMonitor *self = g_object_new (GDK_TYPE_HARMONY_MONITOR,
                                          "display", display,
                                          NULL);

  _gdk_harmony_monitor_update (self);

  return self;
}