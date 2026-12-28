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

#include "gdksurfaceprivate.h"

#include "gdkharmonysurface.h"

G_BEGIN_DECLS

struct _GdkHarmonySurface
{
  GdkSurface parent_instance;

  double scale;

  /* Backing store for the surface in device pixels. The cairo context paints
   * directly into it; the GL context replaces its contents with a readback
   * of the offscreen framebuffer. */
  cairo_surface_t *buffer;
  int buffer_width;
  int buffer_height;
};

struct _GdkHarmonySurfaceClass
{
  GdkSurfaceClass parent_class;
};

void _gdk_harmony_surface_apply_frame (GdkHarmonySurface *self,
                                       int x,
                                       int y,
                                       int width,
                                       int height);
cairo_surface_t *_gdk_harmony_surface_ensure_buffer (GdkHarmonySurface *self,
                                                     int width,
                                                     int height);
void _gdk_harmony_surface_set_buffer (GdkHarmonySurface *self,
                                      cairo_surface_t *buffer);
cairo_surface_t *_gdk_harmony_surface_get_buffer (GdkHarmonySurface *self);
void _gdk_harmony_surface_forget_surface (GdkHarmonySurface *self);

G_END_DECLS