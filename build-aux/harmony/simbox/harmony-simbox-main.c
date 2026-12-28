/*
 * Copyright (c) 2026 The GTK Team
 * SPDX-License-Identifier: LGPL-2.1-or-later
 *
 * simbox: host-side execution harness for the harmony GDK backend.
 *
 * It creates an in-memory native window, opens the harmony display, runs the
 * gtk4-demo application on it, and saves a PNG screenshot of the last
 * presented frame. GSK_RENDERER is passed through unchanged so the same
 * binary can verify every renderer.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <cairo.h>
#include <gdk/gdk.h>
#include <gtk/gtk.h>
#include <gdk/harmony/gdkharmony.h>

#include "native_window/external_window.h"

extern int gtk4_demo_main (int argc, char **argv);

typedef struct
{
  OHNativeWindow *window;
  char *screenshot;
  guint timeout_id;
} SimboxState;

static gboolean
simbox_quit_cb (gpointer data)
{
  GApplication *app = g_application_get_default ();

  if (app != NULL)
    g_application_quit (app);
  else
    exit (0);

  return G_SOURCE_REMOVE;
}

static gboolean
simbox_screenshot_cb (gpointer data)
{
  SimboxState *state = data;
  int width = 0, height = 0;
  const unsigned char *pixels;
  cairo_surface_t *surface;
  cairo_status_t status;

  pixels = harmony_simbox_window_get_pixels (state->window, &width, &height);
  surface = cairo_image_surface_create_for_data ((unsigned char *) pixels,
                                                 CAIRO_FORMAT_ARGB32,
                                                 width, height, width * 4);
  status = cairo_surface_write_to_png (surface, state->screenshot);
  if (status == CAIRO_STATUS_SUCCESS)
    {
      printf ("SIMBOX_SCREENSHOT=%s width=%d height=%d renderer=%s\n",
              state->screenshot, width, height,
              g_getenv ("GSK_RENDERER") ? g_getenv ("GSK_RENDERER") : "default");
      fflush (stdout);
    }
  else
    {
      printf ("SIMBOX_SCREENSHOT_FAILED=%s error=%s\n",
              state->screenshot, cairo_status_to_string (status));
      fflush (stdout);
      state->timeout_id = g_timeout_add (10, simbox_quit_cb, NULL);
      cairo_surface_destroy (surface);
      return G_SOURCE_REMOVE;
    }
  cairo_surface_destroy (surface);

  state->timeout_id = g_timeout_add (250, simbox_quit_cb, NULL);
  return G_SOURCE_REMOVE;
}

int
main (int argc, char **argv)
{
  int width = 1024;
  int height = 768;
  double scale = 1.0;
  int delay_ms = 2500;
  const char *demo = g_getenv ("GTK_HARMONY_DEMO");
  const char *screenshot = "screenshot.png";
  SimboxState state = { 0 };
  GdkDisplay *display;
  char *demo_arg = NULL;
  char *demo_argv[3];
  int demo_argc = 1;

  for (int i = 1; i < argc; i++)
    {
      if (strcmp (argv[i], "--width") == 0 && i + 1 < argc)
        width = atoi (argv[++i]);
      else if (strcmp (argv[i], "--height") == 0 && i + 1 < argc)
        height = atoi (argv[++i]);
      else if (strcmp (argv[i], "--scale") == 0 && i + 1 < argc)
        scale = atof (argv[++i]);
      else if (strcmp (argv[i], "--screenshot") == 0 && i + 1 < argc)
        screenshot = argv[++i];
      else if (strcmp (argv[i], "--delay") == 0 && i + 1 < argc)
        delay_ms = atoi (argv[++i]);
      else if (strcmp (argv[i], "--demo") == 0 && i + 1 < argc)
        demo = argv[++i];
    }

  gdk_harmony_init ();

  if (!gtk_init_check ())
    {
      fprintf (stderr, "simbox: gtk_init_check failed (GDK_BACKEND=harmony)\n");
      return 1;
    }

  display = gdk_display_get_default ();
  if (display == NULL || !GDK_IS_HARMONY_DISPLAY (display))
    {
      fprintf (stderr, "simbox: harmony display is not the default display\n");
      return 1;
    }

  state.window = harmony_simbox_window_new (width, height);
  state.screenshot = (char *) screenshot;

  gdk_harmony_display_set_native_window (GDK_HARMONY_DISPLAY (display), state.window);
  gdk_harmony_display_notify_resize (GDK_HARMONY_DISPLAY (display),
                                     width, height, scale);

  g_timeout_add (delay_ms, simbox_screenshot_cb, &state);

  demo_argv[0] = (char *) "gtk4-demo";
  if (demo != NULL && demo[0] != '\0')
    {
      demo_arg = g_strdup_printf ("--run=%s", demo);
      demo_argv[demo_argc++] = demo_arg;
    }
  demo_argv[demo_argc] = NULL;

  gtk4_demo_main (demo_argc, demo_argv);

  g_free (demo_arg);
  harmony_simbox_window_free (state.window);

  return 0;
}
