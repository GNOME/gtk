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

#include "gdkharmonykeymap-private.h"
#include "gdkharmonykeysyms-private.h"

#define GDK_HARMONY_KEYCODE_MIN 2000
#define GDK_HARMONY_KEYCODE_MAX 2122

G_DEFINE_TYPE (GdkHarmonyKeymap, gdk_harmony_keymap, GDK_TYPE_KEYMAP)

static PangoDirection
gdk_harmony_keymap_get_direction (GdkKeymap *keymap)
{
  return PANGO_DIRECTION_NEUTRAL;
}

static gboolean
gdk_harmony_keymap_have_bidi_layouts (GdkKeymap *keymap)
{
  return FALSE;
}

static gboolean
gdk_harmony_keymap_get_caps_lock_state (GdkKeymap *keymap)
{
  return FALSE;
}

static gboolean
gdk_harmony_keymap_get_num_lock_state (GdkKeymap *keymap)
{
  return FALSE;
}

static gboolean
gdk_harmony_keymap_get_scroll_lock_state (GdkKeymap *keymap)
{
  return FALSE;
}

static gboolean
gdk_harmony_keymap_get_entries_for_keyval (GdkKeymap *keymap,
                                           guint      keyval,
                                           GArray    *keys)
{
  if (keyval == GDK_KEY_VoidSymbol)
    return FALSE;

  for (guint keycode = GDK_HARMONY_KEYCODE_MIN;
       keycode <= GDK_HARMONY_KEYCODE_MAX;
       keycode++)
    {
      guint normal = _gdk_harmony_keysyms_translate_keycode (keycode, FALSE);
      guint shifted = _gdk_harmony_keysyms_translate_keycode (keycode, TRUE);

      if (normal == keyval)
        {
          GdkKeymapKey key = { .keycode = keycode, .group = 0, .level = 0 };
          g_array_append_val (keys, key);
        }
      else if (shifted == keyval && shifted != normal)
        {
          GdkKeymapKey key = { .keycode = keycode, .group = 0, .level = 1 };
          g_array_append_val (keys, key);
        }
    }

  return keys->len > 0;
}

static gboolean
gdk_harmony_keymap_get_entries_for_keycode (GdkKeymap     *keymap,
                                            guint          hardware_keycode,
                                            GdkKeymapKey **keys,
                                            guint        **keyvals,
                                            int           *n_entries)
{
  guint normal = _gdk_harmony_keysyms_translate_keycode (hardware_keycode, FALSE);
  guint shifted = _gdk_harmony_keysyms_translate_keycode (hardware_keycode, TRUE);

  if (normal == GDK_KEY_VoidSymbol)
    return FALSE;

  if (shifted == GDK_KEY_VoidSymbol)
    shifted = normal;

  if (normal == shifted)
    {
      if (keys)
        {
          *keys = g_new0 (GdkKeymapKey, 1);
          (*keys)[0].keycode = hardware_keycode;
        }
      if (keyvals)
        {
          *keyvals = g_new (guint, 1);
          (*keyvals)[0] = normal;
        }
      if (n_entries)
        *n_entries = 1;
      return TRUE;
    }

  if (keys)
    {
      *keys = g_new0 (GdkKeymapKey, 2);
      (*keys)[0] = (GdkKeymapKey) { .keycode = hardware_keycode, .group = 0, .level = 0 };
      (*keys)[1] = (GdkKeymapKey) { .keycode = hardware_keycode, .group = 0, .level = 1 };
    }
  if (keyvals)
    {
      *keyvals = g_new (guint, 2);
      (*keyvals)[0] = normal;
      (*keyvals)[1] = shifted;
    }
  if (n_entries)
    *n_entries = 2;

  return TRUE;
}

static guint
gdk_harmony_keymap_lookup_key (GdkKeymap          *keymap,
                               const GdkKeymapKey *key)
{
  return _gdk_harmony_keysyms_translate_keycode (key->keycode, key->level >= 1);
}

static gboolean
gdk_harmony_keymap_translate_keyboard_state (GdkKeymap       *keymap,
                                             guint            hardware_keycode,
                                             GdkModifierType  state,
                                             int              group,
                                             guint           *keyval,
                                             int             *effective_group,
                                             int             *level,
                                             GdkModifierType *consumed_modifiers)
{
  guint normal = _gdk_harmony_keysyms_translate_keycode (hardware_keycode, FALSE);
  guint shifted = _gdk_harmony_keysyms_translate_keycode (hardware_keycode, TRUE);
  gboolean use_shift = (state & (GDK_SHIFT_MASK | GDK_LOCK_MASK)) != 0;
  guint translated;

  if (normal == GDK_KEY_VoidSymbol)
    return FALSE;

  if (shifted == GDK_KEY_VoidSymbol)
    shifted = normal;

  translated = use_shift ? shifted : normal;

  if (keyval)
    *keyval = translated;
  if (effective_group)
    *effective_group = 0;
  if (level)
    *level = (shifted != normal && use_shift) ? 1 : 0;
  if (consumed_modifiers)
    *consumed_modifiers = (shifted != normal && use_shift) ? GDK_SHIFT_MASK : 0;

  return TRUE;
}

static void
gdk_harmony_keymap_class_init (GdkHarmonyKeymapClass *klass)
{
  GdkKeymapClass *keymap_class = GDK_KEYMAP_CLASS (klass);

  keymap_class->get_direction = gdk_harmony_keymap_get_direction;
  keymap_class->have_bidi_layouts = gdk_harmony_keymap_have_bidi_layouts;
  keymap_class->get_caps_lock_state = gdk_harmony_keymap_get_caps_lock_state;
  keymap_class->get_num_lock_state = gdk_harmony_keymap_get_num_lock_state;
  keymap_class->get_scroll_lock_state = gdk_harmony_keymap_get_scroll_lock_state;
  keymap_class->get_entries_for_keyval = gdk_harmony_keymap_get_entries_for_keyval;
  keymap_class->get_entries_for_keycode = gdk_harmony_keymap_get_entries_for_keycode;
  keymap_class->lookup_key = gdk_harmony_keymap_lookup_key;
  keymap_class->translate_keyboard_state = gdk_harmony_keymap_translate_keyboard_state;
}

static void
gdk_harmony_keymap_init (GdkHarmonyKeymap *self)
{
}