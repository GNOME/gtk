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

#if !defined (__GDK_HARMONY_H_INSIDE__) && !defined (GTK_COMPILATION)
#error "Only <gdk/harmony/gdkharmony.h> can be included directly."
#endif

#include <gdk/gdk.h>

G_BEGIN_DECLS

typedef struct _GdkHarmonySurface GdkHarmonySurface;
typedef struct _GdkHarmonySurfaceClass GdkHarmonySurfaceClass;

#define GDK_TYPE_HARMONY_SURFACE (gdk_harmony_surface_get_type ())
#define GDK_HARMONY_SURFACE(object) (G_TYPE_CHECK_INSTANCE_CAST ((object), GDK_TYPE_HARMONY_SURFACE, GdkHarmonySurface))
#define GDK_IS_HARMONY_SURFACE(object) (G_TYPE_CHECK_INSTANCE_TYPE ((object), GDK_TYPE_HARMONY_SURFACE))

GDK_AVAILABLE_IN_4_26
GType gdk_harmony_surface_get_type (void);

typedef struct _GdkHarmonyToplevel GdkHarmonyToplevel;
typedef struct _GdkHarmonyToplevelClass GdkHarmonyToplevelClass;

#define GDK_TYPE_HARMONY_TOPLEVEL (gdk_harmony_toplevel_get_type ())
#define GDK_HARMONY_TOPLEVEL(object) (G_TYPE_CHECK_INSTANCE_CAST ((object), GDK_TYPE_HARMONY_TOPLEVEL, GdkHarmonyToplevel))
#define GDK_IS_HARMONY_TOPLEVEL(object) (G_TYPE_CHECK_INSTANCE_TYPE ((object), GDK_TYPE_HARMONY_TOPLEVEL))

GDK_AVAILABLE_IN_4_26
GType gdk_harmony_toplevel_get_type (void);

typedef struct _GdkHarmonyPopup GdkHarmonyPopup;
typedef struct _GdkHarmonyPopupClass GdkHarmonyPopupClass;

#define GDK_TYPE_HARMONY_POPUP (gdk_harmony_popup_get_type ())
#define GDK_HARMONY_POPUP(object) (G_TYPE_CHECK_INSTANCE_CAST ((object), GDK_TYPE_HARMONY_POPUP, GdkHarmonyPopup))
#define GDK_IS_HARMONY_POPUP(object) (G_TYPE_CHECK_INSTANCE_TYPE ((object), GDK_TYPE_HARMONY_POPUP))

GDK_AVAILABLE_IN_4_26
GType gdk_harmony_popup_get_type (void);

G_DEFINE_AUTOPTR_CLEANUP_FUNC (GdkHarmonySurface, g_object_unref)

G_END_DECLS
