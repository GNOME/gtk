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

#include "gdkharmonykeysyms-private.h"

/* Key codes as delivered by the native XComponent key event. */
#define HARMONY_KEY_0              2000
#define HARMONY_KEY_9              2009
#define HARMONY_KEY_STAR           2010
#define HARMONY_KEY_POUND          2011
#define HARMONY_KEY_DPAD_UP        2012
#define HARMONY_KEY_DPAD_DOWN      2013
#define HARMONY_KEY_DPAD_LEFT      2014
#define HARMONY_KEY_DPAD_RIGHT     2015
#define HARMONY_KEY_DPAD_CENTER    2016
#define HARMONY_KEY_A              2017
#define HARMONY_KEY_Z              2042
#define HARMONY_KEY_COMMA          2043
#define HARMONY_KEY_PERIOD         2044
#define HARMONY_KEY_ALT_LEFT       2045
#define HARMONY_KEY_ALT_RIGHT      2046
#define HARMONY_KEY_SHIFT_LEFT     2047
#define HARMONY_KEY_SHIFT_RIGHT    2048
#define HARMONY_KEY_TAB            2049
#define HARMONY_KEY_SPACE          2050
#define HARMONY_KEY_ENTER          2054
#define HARMONY_KEY_DEL            2055
#define HARMONY_KEY_GRAVE          2056
#define HARMONY_KEY_MINUS          2057
#define HARMONY_KEY_EQUALS         2058
#define HARMONY_KEY_LEFT_BRACKET   2059
#define HARMONY_KEY_RIGHT_BRACKET  2060
#define HARMONY_KEY_BACKSLASH      2061
#define HARMONY_KEY_SEMICOLON      2062
#define HARMONY_KEY_APOSTROPHE     2063
#define HARMONY_KEY_SLASH          2064
#define HARMONY_KEY_AT             2065
#define HARMONY_KEY_PLUS           2066
#define HARMONY_KEY_PAGE_UP        2068
#define HARMONY_KEY_PAGE_DOWN      2069
#define HARMONY_KEY_ESCAPE         2070
#define HARMONY_KEY_FORWARD_DEL    2071
#define HARMONY_KEY_CTRL_LEFT      2072
#define HARMONY_KEY_CTRL_RIGHT     2073
#define HARMONY_KEY_CAPS_LOCK      2074
#define HARMONY_KEY_SCROLL_LOCK    2075
#define HARMONY_KEY_META_LEFT      2076
#define HARMONY_KEY_META_RIGHT     2077
#define HARMONY_KEY_MOVE_HOME      2081
#define HARMONY_KEY_MOVE_END       2082
#define HARMONY_KEY_INSERT         2083
#define HARMONY_KEY_F1             2090
#define HARMONY_KEY_F12            2101
#define HARMONY_KEY_NUM_LOCK       2102
#define HARMONY_KEY_NUMPAD_0       2103
#define HARMONY_KEY_NUMPAD_9       2112
#define HARMONY_KEY_NUMPAD_DIVIDE  2113
#define HARMONY_KEY_NUMPAD_MULTIPLY 2114
#define HARMONY_KEY_NUMPAD_SUBTRACT 2115
#define HARMONY_KEY_NUMPAD_ADD     2116
#define HARMONY_KEY_NUMPAD_DOT     2117
#define HARMONY_KEY_NUMPAD_ENTER   2119

typedef struct
{
  guint keycode;
  guint normal;
  guint shifted;
} HarmonyKeyEntry;

static const HarmonyKeyEntry key_table[] = {
  /* Letters */
  { 2017, GDK_KEY_a, GDK_KEY_A }, { 2018, GDK_KEY_b, GDK_KEY_B },
  { 2019, GDK_KEY_c, GDK_KEY_C }, { 2020, GDK_KEY_d, GDK_KEY_D },
  { 2021, GDK_KEY_e, GDK_KEY_E }, { 2022, GDK_KEY_f, GDK_KEY_F },
  { 2023, GDK_KEY_g, GDK_KEY_G }, { 2024, GDK_KEY_h, GDK_KEY_H },
  { 2025, GDK_KEY_i, GDK_KEY_I }, { 2026, GDK_KEY_j, GDK_KEY_J },
  { 2027, GDK_KEY_k, GDK_KEY_K }, { 2028, GDK_KEY_l, GDK_KEY_L },
  { 2029, GDK_KEY_m, GDK_KEY_M }, { 2030, GDK_KEY_n, GDK_KEY_N },
  { 2031, GDK_KEY_o, GDK_KEY_O }, { 2032, GDK_KEY_p, GDK_KEY_P },
  { 2033, GDK_KEY_q, GDK_KEY_Q }, { 2034, GDK_KEY_r, GDK_KEY_R },
  { 2035, GDK_KEY_s, GDK_KEY_S }, { 2036, GDK_KEY_t, GDK_KEY_T },
  { 2037, GDK_KEY_u, GDK_KEY_U }, { 2038, GDK_KEY_v, GDK_KEY_V },
  { 2039, GDK_KEY_w, GDK_KEY_W }, { 2040, GDK_KEY_x, GDK_KEY_X },
  { 2041, GDK_KEY_y, GDK_KEY_Y }, { 2042, GDK_KEY_z, GDK_KEY_Z },

  /* Digits and punctuation */
  { 2000, GDK_KEY_0, GDK_KEY_parenright },
  { 2001, GDK_KEY_1, GDK_KEY_exclam },
  { 2002, GDK_KEY_2, GDK_KEY_at },
  { 2003, GDK_KEY_3, GDK_KEY_numbersign },
  { 2004, GDK_KEY_4, GDK_KEY_dollar },
  { 2005, GDK_KEY_5, GDK_KEY_percent },
  { 2006, GDK_KEY_6, GDK_KEY_asciicircum },
  { 2007, GDK_KEY_7, GDK_KEY_ampersand },
  { 2008, GDK_KEY_8, GDK_KEY_asterisk },
  { 2009, GDK_KEY_9, GDK_KEY_parenleft },
  { HARMONY_KEY_STAR, GDK_KEY_asterisk, GDK_KEY_asterisk },
  { HARMONY_KEY_POUND, GDK_KEY_numbersign, GDK_KEY_numbersign },
  { 2043, GDK_KEY_comma, GDK_KEY_less },
  { 2044, GDK_KEY_period, GDK_KEY_greater },
  { 2056, GDK_KEY_grave, GDK_KEY_asciitilde },
  { 2057, GDK_KEY_minus, GDK_KEY_underscore },
  { 2058, GDK_KEY_equal, GDK_KEY_plus },
  { 2059, GDK_KEY_bracketleft, GDK_KEY_braceleft },
  { 2060, GDK_KEY_bracketright, GDK_KEY_braceright },
  { 2061, GDK_KEY_backslash, GDK_KEY_bar },
  { 2062, GDK_KEY_semicolon, GDK_KEY_colon },
  { 2063, GDK_KEY_apostrophe, GDK_KEY_quotedbl },
  { 2064, GDK_KEY_slash, GDK_KEY_question },
  { 2065, GDK_KEY_at, GDK_KEY_at },
  { 2066, GDK_KEY_plus, GDK_KEY_plus },

  /* Editing and navigation */
  { HARMONY_KEY_DPAD_UP, GDK_KEY_Up, GDK_KEY_Up },
  { HARMONY_KEY_DPAD_DOWN, GDK_KEY_Down, GDK_KEY_Down },
  { HARMONY_KEY_DPAD_LEFT, GDK_KEY_Left, GDK_KEY_Left },
  { HARMONY_KEY_DPAD_RIGHT, GDK_KEY_Right, GDK_KEY_Right },
  { HARMONY_KEY_DPAD_CENTER, GDK_KEY_Return, GDK_KEY_Return },
  { HARMONY_KEY_TAB, GDK_KEY_Tab, GDK_KEY_ISO_Left_Tab },
  { HARMONY_KEY_SPACE, GDK_KEY_space, GDK_KEY_space },
  { HARMONY_KEY_ENTER, GDK_KEY_Return, GDK_KEY_Return },
  { HARMONY_KEY_DEL, GDK_KEY_BackSpace, GDK_KEY_BackSpace },
  { HARMONY_KEY_ESCAPE, GDK_KEY_Escape, GDK_KEY_Escape },
  { HARMONY_KEY_FORWARD_DEL, GDK_KEY_Delete, GDK_KEY_Delete },
  { HARMONY_KEY_PAGE_UP, GDK_KEY_Page_Up, GDK_KEY_Page_Up },
  { HARMONY_KEY_PAGE_DOWN, GDK_KEY_Page_Down, GDK_KEY_Page_Down },
  { HARMONY_KEY_MOVE_HOME, GDK_KEY_Home, GDK_KEY_Home },
  { HARMONY_KEY_MOVE_END, GDK_KEY_End, GDK_KEY_End },
  { HARMONY_KEY_INSERT, GDK_KEY_Insert, GDK_KEY_Insert },

  /* Modifiers */
  { HARMONY_KEY_SHIFT_LEFT, GDK_KEY_Shift_L, GDK_KEY_Shift_L },
  { HARMONY_KEY_SHIFT_RIGHT, GDK_KEY_Shift_R, GDK_KEY_Shift_R },
  { HARMONY_KEY_CTRL_LEFT, GDK_KEY_Control_L, GDK_KEY_Control_L },
  { HARMONY_KEY_CTRL_RIGHT, GDK_KEY_Control_R, GDK_KEY_Control_R },
  { HARMONY_KEY_ALT_LEFT, GDK_KEY_Alt_L, GDK_KEY_Alt_L },
  { HARMONY_KEY_ALT_RIGHT, GDK_KEY_Alt_R, GDK_KEY_Alt_R },
  { HARMONY_KEY_META_LEFT, GDK_KEY_Meta_L, GDK_KEY_Meta_L },
  { HARMONY_KEY_META_RIGHT, GDK_KEY_Meta_R, GDK_KEY_Meta_R },
  { HARMONY_KEY_CAPS_LOCK, GDK_KEY_Caps_Lock, GDK_KEY_Caps_Lock },
  { HARMONY_KEY_SCROLL_LOCK, GDK_KEY_Scroll_Lock, GDK_KEY_Scroll_Lock },
  { HARMONY_KEY_NUM_LOCK, GDK_KEY_Num_Lock, GDK_KEY_Num_Lock },

  /* Function keys */
  { 2090, GDK_KEY_F1, GDK_KEY_F1 },   { 2091, GDK_KEY_F2, GDK_KEY_F2 },
  { 2092, GDK_KEY_F3, GDK_KEY_F3 },   { 2093, GDK_KEY_F4, GDK_KEY_F4 },
  { 2094, GDK_KEY_F5, GDK_KEY_F5 },   { 2095, GDK_KEY_F6, GDK_KEY_F6 },
  { 2096, GDK_KEY_F7, GDK_KEY_F7 },   { 2097, GDK_KEY_F8, GDK_KEY_F8 },
  { 2098, GDK_KEY_F9, GDK_KEY_F9 },   { 2099, GDK_KEY_F10, GDK_KEY_F10 },
  { 2100, GDK_KEY_F11, GDK_KEY_F11 }, { 2101, GDK_KEY_F12, GDK_KEY_F12 },

  /* Numeric keypad */
  { HARMONY_KEY_NUMPAD_0, GDK_KEY_KP_0, GDK_KEY_KP_Insert },
  { 2104, GDK_KEY_KP_1, GDK_KEY_KP_End },
  { 2105, GDK_KEY_KP_2, GDK_KEY_KP_Down },
  { 2106, GDK_KEY_KP_3, GDK_KEY_KP_Page_Down },
  { 2107, GDK_KEY_KP_4, GDK_KEY_KP_Left },
  { 2108, GDK_KEY_KP_5, GDK_KEY_KP_Begin },
  { 2109, GDK_KEY_KP_6, GDK_KEY_KP_Right },
  { 2110, GDK_KEY_KP_7, GDK_KEY_KP_Home },
  { 2111, GDK_KEY_KP_8, GDK_KEY_KP_Up },
  { 2112, GDK_KEY_KP_9, GDK_KEY_KP_Page_Up },
  { HARMONY_KEY_NUMPAD_DIVIDE, GDK_KEY_KP_Divide, GDK_KEY_KP_Divide },
  { HARMONY_KEY_NUMPAD_MULTIPLY, GDK_KEY_KP_Multiply, GDK_KEY_KP_Multiply },
  { HARMONY_KEY_NUMPAD_SUBTRACT, GDK_KEY_KP_Subtract, GDK_KEY_KP_Subtract },
  { HARMONY_KEY_NUMPAD_ADD, GDK_KEY_KP_Add, GDK_KEY_KP_Add },
  { HARMONY_KEY_NUMPAD_DOT, GDK_KEY_KP_Decimal, GDK_KEY_KP_Delete },
  { HARMONY_KEY_NUMPAD_ENTER, GDK_KEY_KP_Enter, GDK_KEY_KP_Enter },
};

static const HarmonyKeyEntry *
find_entry (guint keycode)
{
  for (guint i = 0; i < G_N_ELEMENTS (key_table); i++)
    {
      if (key_table[i].keycode == keycode)
        return &key_table[i];
    }

  return NULL;
}

guint
_gdk_harmony_keysyms_translate_keycode (guint    keycode,
                                        gboolean shifted)
{
  const HarmonyKeyEntry *entry = find_entry (keycode);

  if (entry == NULL)
    return GDK_KEY_VoidSymbol;

  return shifted ? entry->shifted : entry->normal;
}

guint
_gdk_harmony_keyval_to_keycode (guint keyval)
{
  for (guint i = 0; i < G_N_ELEMENTS (key_table); i++)
    {
      if (key_table[i].normal == keyval || key_table[i].shifted == keyval)
        return key_table[i].keycode;
    }

  return 0;
}