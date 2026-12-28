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

/**
 * GdkHarmonyMainFunc:
 * @user_data: user data passed to gdk_harmony_main()
 *
 * Callback invoked once the harmony application shell is ready and the
 * environment has been prepared for GTK. It typically calls gtk_init()
 * and constructs the application UI.
 */
typedef void (*GdkHarmonyMainFunc) (gpointer user_data);

GDK_AVAILABLE_IN_4_26
void gdk_harmony_init         (void);
GDK_AVAILABLE_IN_4_26
void gdk_harmony_main         (GdkHarmonyMainFunc main_func,
                               gpointer           user_data);
GDK_AVAILABLE_IN_4_26
void gdk_harmony_quit         (void);

G_END_DECLS