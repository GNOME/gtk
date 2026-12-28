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

#include "gdkharmonyinit-private.h"

/* Point GLib and GTK at the files shipped in the application package before
 * gtk_init(). The launcher sets GTK_HARMONY_DATA_DIR to the directory that
 * contains share/, etc/ and lib/ (the install prefix inside the package). */
void
_gdk_harmony_init_bootstrap_environment (void)
{
  const char *data_dir = g_getenv ("GTK_HARMONY_DATA_DIR");
  char *share = NULL;
  char *schemas = NULL;
  char *pixbuf = NULL;
  char *locale = NULL;

  g_setenv ("GDK_BACKEND", "harmony", FALSE);

  if (data_dir == NULL || data_dir[0] == '\0')
    return;

  share = g_build_filename (data_dir, "share", NULL);
  g_setenv ("XDG_DATA_DIRS", share, FALSE);

  schemas = g_build_filename (data_dir, "share", "glib-2.0", "schemas", NULL);
  g_setenv ("GSETTINGS_SCHEMA_DIR", schemas, FALSE);

  locale = g_build_filename (data_dir, "share", "locale", NULL);
  g_setenv ("GTK_LOCALEDIR", locale, FALSE);

  pixbuf = g_build_filename (data_dir, "lib", "gdk-pixbuf-2.0", "2.10.0", "loaders.cache", NULL);
  if (g_file_test (pixbuf, G_FILE_TEST_IS_REGULAR))
    g_setenv ("GDK_PIXBUF_MODULE_FILE", pixbuf, FALSE);

  g_free (share);
  g_free (schemas);
  g_free (pixbuf);
  g_free (locale);
}

void
gdk_harmony_init (void)
{
  _gdk_harmony_init_bootstrap_environment ();
}

void
gdk_harmony_main (GdkHarmonyMainFunc main_func,
                  gpointer user_data)
{
  g_return_if_fail (main_func != NULL);

  gdk_harmony_init ();
  main_func (user_data);
}

void
gdk_harmony_quit (void)
{
}
