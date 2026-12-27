/*
 * Copyright © 2019 Benjamin Otte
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
 * Authors: Benjamin Otte <otte@gnome.org>
 */

#pragma once

#include <gtk/gtk.h>

#include "node-editor-application.h"

#define NODE_EDITOR_WINDOW_TYPE (node_editor_window_get_type ())
G_DECLARE_FINAL_TYPE (NodeEditorWindow, node_editor_window, NODE, EDITOR_WINDOW, GtkApplicationWindow)

NodeEditorWindow *      node_editor_window_new          (NodeEditorApplication  *application);

gboolean                node_editor_window_load         (NodeEditorWindow       *self,
                                                         GFile                  *file);

char *                  get_autosave_path               (const char             *suffix);
