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

#include "gdkmonitorprivate.h"

#include "gdkharmonymonitor.h"

G_BEGIN_DECLS

struct _GdkHarmonyMonitor
{
  GdkMonitor parent_instance;
};

struct _GdkHarmonyMonitorClass
{
  GdkMonitorClass parent_class;
};

GdkHarmonyMonitor *_gdk_harmony_monitor_new (GdkDisplay *display);
void _gdk_harmony_monitor_update (GdkHarmonyMonitor *self);

G_END_DECLS