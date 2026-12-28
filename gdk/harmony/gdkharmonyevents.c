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

#include "gdkeventsprivate.h"

#include "gdkharmonydisplay-private.h"
#include "gdkharmonyevents-private.h"
#include "gdkharmonykeysyms-private.h"

static double pointer_x;
static double pointer_y;
static GdkModifierType key_modifiers;
static GdkModifierType button_modifiers;
static GdkHarmonySurface *pointer_surface; /* weak */
static guint32 last_mouse_time;

void
_gdk_harmony_events_get_pointer_state (double *x,
                                       double *y,
                                       GdkModifierType *state)
{
  if (x)
    *x = pointer_x;
  if (y)
    *y = pointer_y;
  if (state)
    *state = key_modifiers | button_modifiers;
}

void
_gdk_harmony_events_forget_surface (GdkHarmonySurface *surface)
{
  if (pointer_surface == surface)
    pointer_surface = NULL;
}

static guint32
event_time_now (void)
{
  return (guint32) (g_get_monotonic_time () / 1000);
}

static GdkHarmonyDisplay *
get_display (void)
{
  return gdk_harmony_display_get_instance ();
}

static void
update_pointer_surface (GdkHarmonyDisplay *display,
                        GdkHarmonySurface *new_surface,
                        double x,
                        double y,
                        guint32 time)
{
  GdkModifierType state = key_modifiers | button_modifiers;

  if (new_surface == pointer_surface)
    return;

  if (pointer_surface != NULL)
    _gdk_harmony_display_deliver_event (display,
                                        gdk_crossing_event_new (GDK_LEAVE_NOTIFY,
                                                                GDK_SURFACE (pointer_surface),
                                                                display->core_pointer,
                                                                time, state, x, y,
                                                                GDK_CROSSING_NORMAL,
                                                                GDK_NOTIFY_NONLINEAR));

  pointer_surface = new_surface;

  if (new_surface != NULL)
    _gdk_harmony_display_deliver_event (display,
                                        gdk_crossing_event_new (GDK_ENTER_NOTIFY,
                                                                GDK_SURFACE (new_surface),
                                                                display->core_pointer,
                                                                time, state, x, y,
                                                                GDK_CROSSING_NORMAL,
                                                                GDK_NOTIFY_NONLINEAR));
}

void
_gdk_harmony_events_deliver_motion (double x,
                                    double y,
                                    guint32 time)
{
  GdkHarmonyDisplay *display = get_display ();
  GdkHarmonySurface *target;
  double local_x = 0;
  double local_y = 0;

  if (display == NULL)
    return;

  pointer_x = x;
  pointer_y = y;
  last_mouse_time = time;

  target = _gdk_harmony_display_surface_at (display, x, y, &local_x, &local_y);
  update_pointer_surface (display, target, local_x, local_y, time);

  if (target == NULL)
    return;

  _gdk_harmony_display_deliver_event (display,
                                      gdk_motion_event_new (GDK_SURFACE (target),
                                                            display->core_pointer,
                                                            NULL, time,
                                                            key_modifiers | button_modifiers,
                                                            local_x, local_y, NULL));
}

void
_gdk_harmony_events_deliver_button (GdkEventType type,
                                    guint button,
                                    double x,
                                    double y,
                                    guint32 time)
{
  GdkHarmonyDisplay *display = get_display ();
  GdkHarmonySurface *target;
  double local_x = 0;
  double local_y = 0;
  GdkModifierType button_mask;
  GdkModifierType state;

  if (display == NULL || button < 1 || button > 9)
    return;

  pointer_x = x;
  pointer_y = y;
  last_mouse_time = time;

  target = _gdk_harmony_display_surface_at (display, x, y, &local_x, &local_y);
  if (target == NULL)
    return;

  update_pointer_surface (display, target, local_x, local_y, time);

  button_mask = (GdkModifierType) (GDK_BUTTON1_MASK << (button - 1));
  if (type == GDK_BUTTON_PRESS)
    button_modifiers |= button_mask;

  state = key_modifiers | button_modifiers;
  _gdk_harmony_display_deliver_event (display,
                                      gdk_button_event_new (type,
                                                            GDK_SURFACE (target),
                                                            display->core_pointer,
                                                            NULL, time, state,
                                                            button, local_x, local_y, NULL));

  if (type == GDK_BUTTON_RELEASE)
    button_modifiers &= ~button_mask;
}

void
_gdk_harmony_events_deliver_scroll (double dx,
                                    double dy,
                                    double x,
                                    double y,
                                    guint32 time)
{
  GdkHarmonyDisplay *display = get_display ();
  GdkHarmonySurface *target;
  double local_x = 0;
  double local_y = 0;

  if (display == NULL)
    return;

  pointer_x = x;
  pointer_y = y;

  target = _gdk_harmony_display_surface_at (display, x, y, &local_x, &local_y);
  if (target == NULL)
    return;

  update_pointer_surface (display, target, local_x, local_y, time);

  _gdk_harmony_display_deliver_event (display,
                                      gdk_scroll_event_new (GDK_SURFACE (target),
                                                            display->core_pointer,
                                                            NULL, time,
                                                            key_modifiers | button_modifiers,
                                                            dx, dy, FALSE,
                                                            GDK_SCROLL_UNIT_SURFACE,
                                                            GDK_SCROLL_RELATIVE_DIRECTION_UNKNOWN));
}

void
_gdk_harmony_events_deliver_touch (GdkEventType type,
                                   int sequence_id,
                                   double x,
                                   double y,
                                   guint32 time)
{
  GdkHarmonyDisplay *display = get_display ();
  GdkHarmonySurface *target;
  double local_x = 0;
  double local_y = 0;

  if (display == NULL)
    return;

  pointer_x = x;
  pointer_y = y;

  target = _gdk_harmony_display_surface_at (display, x, y, &local_x, &local_y);
  if (target == NULL)
    return;

  _gdk_harmony_display_deliver_event (display,
                                      gdk_touch_event_new (type,
                                                           GUINT_TO_POINTER (sequence_id),
                                                           GDK_SURFACE (target),
                                                           display->core_touchscreen,
                                                           time,
                                                           key_modifiers | button_modifiers,
                                                           local_x, local_y,
                                                           NULL,
                                                           FALSE));
}

static gboolean
is_modifier_keyval (guint keyval)
{
  return ((keyval >= GDK_KEY_Shift_L && keyval <= GDK_KEY_Hyper_R) ||
          keyval == GDK_KEY_Caps_Lock ||
          keyval == GDK_KEY_Num_Lock);
}

void
_gdk_harmony_events_deliver_key (gboolean press,
                                 guint keycode,
                                 guint32 time)
{
  GdkHarmonyDisplay *display = get_display ();
  GdkSurface *target;
  GdkModifierType state;
  guint keyval;
  guint normal;
  guint level;
  gboolean is_modifier;
  GdkTranslatedKey translated;
  GdkTranslatedKey no_lock;

  if (display == NULL || display->toplevels == NULL)
    return;

  target = GDK_SURFACE (display->toplevels->data);

  normal = _gdk_harmony_keysyms_translate_keycode (keycode, FALSE);
  is_modifier = is_modifier_keyval (normal);

  if (press)
    {
      switch (keycode)
        {
        case 2047: case 2048: key_modifiers |= GDK_SHIFT_MASK; break;
        case 2072: case 2073: key_modifiers |= GDK_CONTROL_MASK; break;
        case 2045: case 2046: key_modifiers |= GDK_ALT_MASK; break;
        case 2076: case 2077: key_modifiers |= GDK_META_MASK; break;
        case 2074: key_modifiers ^= GDK_LOCK_MASK; break;
        default: break;
        }
    }
  else
    {
      switch (keycode)
        {
        case 2047: case 2048: key_modifiers &= ~GDK_SHIFT_MASK; break;
        case 2072: case 2073: key_modifiers &= ~GDK_CONTROL_MASK; break;
        case 2045: case 2046: key_modifiers &= ~GDK_ALT_MASK; break;
        case 2076: case 2077: key_modifiers &= ~GDK_META_MASK; break;
        default: break;
        }
    }

  state = key_modifiers | button_modifiers;

  if (normal == GDK_KEY_VoidSymbol)
    return;

  if (state & (GDK_SHIFT_MASK | GDK_LOCK_MASK))
    keyval = _gdk_harmony_keysyms_translate_keycode (keycode, TRUE);
  else
    keyval = normal;

  if (keyval == GDK_KEY_VoidSymbol)
    keyval = normal;

  level = (keyval != normal) ? 1 : 0;

  translated.keyval = keyval;
  translated.consumed = level ? GDK_SHIFT_MASK : 0;
  translated.layout = 0;
  translated.level = level;

  no_lock = translated;
  no_lock.consumed = 0;

  _gdk_harmony_display_deliver_event (display,
                                      gdk_key_event_new (press ? GDK_KEY_PRESS : GDK_KEY_RELEASE,
                                                         target,
                                                         display->core_keyboard,
                                                         time ? time : event_time_now (),
                                                         keycode,
                                                         state,
                                                         is_modifier,
                                                         &translated,
                                                         &no_lock,
                                                         NULL));
}