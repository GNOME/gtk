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

#include "gdkharmonyclipboard-private.h"

G_DEFINE_TYPE (GdkHarmonyClipboard, gdk_harmony_clipboard, GDK_TYPE_CLIPBOARD)

static void
gdk_harmony_clipboard_finalize (GObject *object)
{
  GdkHarmonyClipboard *self = GDK_HARMONY_CLIPBOARD (object);

  g_clear_pointer (&self->text, g_free);

  G_OBJECT_CLASS (gdk_harmony_clipboard_parent_class)->finalize (object);
}

static void
gdk_harmony_clipboard_class_init (GdkHarmonyClipboardClass *klass)
{
  GObjectClass *object_class = G_OBJECT_CLASS (klass);

  object_class->finalize = gdk_harmony_clipboard_finalize;
}

static void
gdk_harmony_clipboard_init (GdkHarmonyClipboard *self)
{
}

GdkClipboard *
_gdk_harmony_clipboard_new (GdkDisplay *display)
{
  return g_object_new (GDK_TYPE_HARMONY_CLIPBOARD,
                       "display", display,
                       NULL);
}