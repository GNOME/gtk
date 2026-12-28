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

#pragma once

#include "gdkdisplayprivate.h"
#include "gdkeventsprivate.h"

#include "gdkharmonyclipboard-private.h"
#include "gdkharmonydisplay.h"
#include "gdkharmonymonitor-private.h"
#include "gdkharmonyseat-private.h"
#include "gdkharmonysurface-private.h"

#include <native_window/external_window.h>

G_BEGIN_DECLS

struct _GdkHarmonyDisplay
{
  GdkDisplay parent_instance;

  GdkHarmonyMonitor *monitor;
  GListStore *monitors;
  GdkSeat *seat;
  GdkKeymap *keymap;
  GdkDevice *core_pointer;
  GdkDevice *core_keyboard;
  GdkDevice *core_touchscreen;

  GList *toplevels; /* GdkHarmonySurface, most recent first */
  GList *popups;    /* GdkHarmonySurface, most recent first */

  guint32 next_serial;

  OHNativeWindow *native_window;
  int width;
  int height;
  double scale;

  int buffer_width;
  int buffer_height;
  cairo_surface_t *screen;
  guint present_idle;
  gboolean presenting;
};

struct _GdkHarmonyDisplayClass
{
  GdkDisplayClass parent_class;
};

GdkDisplay *_gdk_harmony_display_open (const char *display_name);
GdkHarmonyDisplay *gdk_harmony_display_get_instance (void);

void _gdk_harmony_display_deliver_event (GdkHarmonyDisplay *self,
                                         GdkEvent *event);
GdkHarmonySurface *_gdk_harmony_display_surface_at (GdkHarmonyDisplay *self,
                                                    double x,
                                                    double y,
                                                    double *local_x,
                                                    double *local_y);
void _gdk_harmony_display_update_monitor (GdkHarmonyDisplay *self);
void _gdk_harmony_display_schedule_present (GdkHarmonyDisplay *self);
void _gdk_harmony_display_present (GdkHarmonyDisplay *self);
void _gdk_harmony_display_window_changed (GdkHarmonyDisplay *self);

G_END_DECLS