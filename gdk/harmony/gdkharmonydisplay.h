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

typedef struct _GdkHarmonyDisplay GdkHarmonyDisplay;
typedef struct _GdkHarmonyDisplayClass GdkHarmonyDisplayClass;

#define GDK_TYPE_HARMONY_DISPLAY (gdk_harmony_display_get_type ())
#define GDK_HARMONY_DISPLAY(object) (G_TYPE_CHECK_INSTANCE_CAST ((object), GDK_TYPE_HARMONY_DISPLAY, GdkHarmonyDisplay))
#define GDK_IS_HARMONY_DISPLAY(object) (G_TYPE_CHECK_INSTANCE_TYPE ((object), GDK_TYPE_HARMONY_DISPLAY))

GDK_AVAILABLE_IN_4_26
GType gdk_harmony_display_get_type (void);

/**
 * GdkHarmonyTouchPhase:
 * @GDK_HARMONY_TOUCH_BEGIN: a finger touched the screen
 * @GDK_HARMONY_TOUCH_UPDATE: a touching finger moved
 * @GDK_HARMONY_TOUCH_END: a finger left the screen
 * @GDK_HARMONY_TOUCH_CANCEL: the gesture was cancelled
 *
 * Touch phases accepted by gdk_harmony_display_inject_touch().
 */
typedef enum
{
  GDK_HARMONY_TOUCH_BEGIN,
  GDK_HARMONY_TOUCH_UPDATE,
  GDK_HARMONY_TOUCH_END,
  GDK_HARMONY_TOUCH_CANCEL
} GdkHarmonyTouchPhase;

/**
 * GdkHarmonyPointerPhase:
 * @GDK_HARMONY_POINTER_MOTION: the pointer moved
 * @GDK_HARMONY_POINTER_ENTER: the pointer entered the content area
 * @GDK_HARMONY_POINTER_LEAVE: the pointer left the content area
 * @GDK_HARMONY_POINTER_BUTTON_PRESS: a pointer button was pressed
 * @GDK_HARMONY_POINTER_BUTTON_RELEASE: a pointer button was released
 *
 * Pointer phases accepted by gdk_harmony_display_inject_pointer().
 */
typedef enum
{
  GDK_HARMONY_POINTER_MOTION,
  GDK_HARMONY_POINTER_ENTER,
  GDK_HARMONY_POINTER_LEAVE,
  GDK_HARMONY_POINTER_BUTTON_PRESS,
  GDK_HARMONY_POINTER_BUTTON_RELEASE
} GdkHarmonyPointerPhase;

GDK_AVAILABLE_IN_4_26
void gdk_harmony_display_set_native_window (GdkHarmonyDisplay *display,
                                            gpointer           native_window);
GDK_AVAILABLE_IN_4_26
void gdk_harmony_display_notify_resize     (GdkHarmonyDisplay *display,
                                            int                width,
                                            int                height,
                                            double             scale);
GDK_AVAILABLE_IN_4_26
void gdk_harmony_display_inject_touch      (GdkHarmonyDisplay    *display,
                                            GdkHarmonyTouchPhase  phase,
                                            int                   sequence_id,
                                            double                x,
                                            double                y,
                                            guint32               time_ms);
GDK_AVAILABLE_IN_4_26
void gdk_harmony_display_inject_pointer    (GdkHarmonyDisplay      *display,
                                            GdkHarmonyPointerPhase  phase,
                                            guint                   button,
                                            double                  x,
                                            double                  y,
                                            guint32                 time_ms);
GDK_AVAILABLE_IN_4_26
void gdk_harmony_display_inject_scroll     (GdkHarmonyDisplay  *display,
                                            double              dx,
                                            double              dy,
                                            double              x,
                                            double              y,
                                            guint32             time_ms);
GDK_AVAILABLE_IN_4_26
void gdk_harmony_display_inject_key        (GdkHarmonyDisplay *display,
                                            gboolean           press,
                                            guint              keycode,
                                            guint32            time_ms);
GDK_AVAILABLE_IN_4_26
void gdk_harmony_display_set_clipboard_text (GdkHarmonyDisplay *display,
                                             const char        *text);
GDK_AVAILABLE_IN_4_26
char *gdk_harmony_display_get_clipboard_text (GdkHarmonyDisplay *display);

G_DEFINE_AUTOPTR_CLEANUP_FUNC (GdkHarmonyDisplay, g_object_unref)

G_END_DECLS