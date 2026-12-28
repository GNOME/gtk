/* gtkharmony.c: Utility functions used by the harmony port
 *
 * Copyright (C) 2026 The GTK Team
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

#include "gtkprivate.h"

/* Applications run from a read-only package, so the compiled-in
 * installation prefix does not exist at runtime. Resolve GTK's data
 * directories relative to GTK_HARMONY_DATA_DIR, which the launcher points
 * at the bundled prefix, and fall back to a directory under HOME. */
static const char *
get_data_dir (void)
{
  static char *path = NULL;

  if (path == NULL)
    {
      const char *env = g_getenv ("GTK_HARMONY_DATA_DIR");

      if (env != NULL && env[0] != '\0')
        path = g_strdup (env);
      else
        path = g_build_filename (g_get_home_dir (), ".gtk-4.0", NULL);
    }

  return path;
}

const char *
_gtk_get_datadir (void)
{
  static char *path = NULL;

  if (path == NULL)
    path = g_build_filename (get_data_dir (), "share", NULL);

  return path;
}

const char *
_gtk_get_libdir (void)
{
  static char *path = NULL;

  if (path == NULL)
    path = g_build_filename (get_data_dir (), "lib", NULL);

  return path;
}

const char *
_gtk_get_localedir (void)
{
  static char *path = NULL;

  if (path == NULL)
    path = g_build_filename (get_data_dir (), "share", "locale", NULL);

  return path;
}

const char *
_gtk_get_sysconfdir (void)
{
  static char *path = NULL;

  if (path == NULL)
    path = g_build_filename (get_data_dir (), "etc", NULL);

  return path;
}

const char *
_gtk_get_data_prefix (void)
{
  return get_data_dir ();
}
