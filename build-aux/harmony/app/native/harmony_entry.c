/*
 * Copyright (c) 2026 The GTK Team
 * SPDX-License-Identifier: LGPL-2.1-or-later
 *
 * Native entry point of the GTK4 demo harmony application.
 *
 * It is loaded by the XComponent declared in pages/Index.ets. The XComponent
 * surface callbacks provide the native window and forward input events into
 * the harmony GDK backend while the GTK main loop runs on a dedicated thread.
 */
#include <napi/native_api.h>
#include <node_api.h>

#include <ace/xcomponent/native_interface_xcomponent.h>
#include <ace/xcomponent/native_xcomponent_key_event.h>

#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include <gdk/gdk.h>
#include <gdk/harmony/gdkharmony.h>
#include <gtk/gtk.h>

extern int gtk4_demo_main (int argc, char **argv);

static OH_NativeXComponent *g_xcomponent;
static void *g_native_window;
static uint64_t g_surface_width;
static uint64_t g_surface_height;
static double g_density = 1.0;
static char *g_resource_dir;
static char *g_files_dir;
static pthread_t g_gtk_thread;
static int g_gtk_started;
static int g_gtk_ready;

static void
mkdir_p (const char *path)
{
  char *copy = strdup (path);
  char *p;

  for (p = copy + 1; *p != '\0'; p++)
    {
      if (*p == '/')
        {
          *p = '\0';
          mkdir (copy, 0700);
          *p = '/';
        }
    }
  mkdir (copy, 0700);
  free (copy);
}

static void
write_fonts_conf (const char *data_dir, const char *files_dir)
{
  char path[1024];
  char fonts[1024];
  char cache[1024];
  FILE *fp;

  snprintf (path, sizeof (path), "%s/fonts.conf", files_dir);
  snprintf (fonts, sizeof (fonts), "%s/share/fonts", data_dir);
  snprintf (cache, sizeof (cache), "%s/fontconfig", files_dir);
  mkdir_p (cache);

  fp = fopen (path, "w");
  if (fp == NULL)
    return;

  fprintf (fp,
           "<?xml version=\"1.0\"?>\n"
           "<!DOCTYPE fontconfig SYSTEM \"urn:fontconfig:fonts.dtd\">\n"
           "<fontconfig>\n"
           "  <dir>%s</dir>\n"
           "  <cachedir>%s</cachedir>\n"
           "  <alias><family>sans-serif</family><prefer><family>DejaVu Sans</family>"
           "<family>Source Han Sans SC</family><family>WenQuanYi Micro Hei</family></prefer></alias>\n"
           "  <alias><family>serif</family><prefer><family>DejaVu Serif</family></prefer></alias>\n"
           "  <alias><family>monospace</family><prefer><family>DejaVu Sans Mono</family></prefer></alias>\n"
           "</fontconfig>\n",
           fonts, cache);
  fclose (fp);

  setenv ("FONTCONFIG_FILE", path, 1);
}

static void
apply_environment (const char *data_dir, const char *files_dir)
{
  char *rawfile;
  char *slot;

  /* ctx.resourceDir points at .../resources/resfile; rawfile lives next to it. */
  rawfile = strdup (g_resource_dir);
  slot = strstr (rawfile, "/resfile");
  if (slot != NULL)
    *slot = '\0';

  if (data_dir == NULL)
    data_dir = rawfile;
  if (files_dir == NULL)
    files_dir = g_files_dir;

  setenv ("HOME", files_dir, 1);
  setenv ("TMPDIR", files_dir, 1);
  setenv ("XDG_CACHE_HOME", files_dir, 1);
  setenv ("XDG_CONFIG_HOME", files_dir, 1);
  setenv ("GTK_HARMONY_DATA_DIR", data_dir, 1);
  write_fonts_conf (data_dir, files_dir);

  free (rawfile);
}

static void
sync_geometry (void)
{
  GdkDisplay *display = gdk_display_get_default ();

  if (display == NULL || !GDK_IS_HARMONY_DISPLAY (display))
    return;

  if (g_native_window != NULL)
    gdk_harmony_display_set_native_window (GDK_HARMONY_DISPLAY (display),
                                           g_native_window);
  if (g_surface_width > 0 && g_surface_height > 0)
    gdk_harmony_display_notify_resize (GDK_HARMONY_DISPLAY (display),
                                       (int) g_surface_width,
                                       (int) g_surface_height,
                                       g_density);
}

static void *
gtk_thread_main (void *data)
{
  char *argv[] = { (char *) "gtk4-demo", NULL };
  GdkDisplay *display;

  gdk_harmony_init ();

  if (!gtk_init_check ())
    return NULL;

  display = gdk_display_get_default ();
  if (display != NULL && GDK_IS_HARMONY_DISPLAY (display))
    {
      if (g_native_window != NULL)
        gdk_harmony_display_set_native_window (GDK_HARMONY_DISPLAY (display),
                                               g_native_window);
      if (g_surface_width > 0 && g_surface_height > 0)
        gdk_harmony_display_notify_resize (GDK_HARMONY_DISPLAY (display),
                                           (int) g_surface_width,
                                           (int) g_surface_height,
                                           g_density);
    }

  g_gtk_ready = 1;
  gtk4_demo_main (1, argv);

  return NULL;
}

static void
touch_phase (OH_NativeXComponent_TouchEventType type,
             GdkHarmonyTouchPhase *phase)
{
  switch (type)
    {
    case OH_NATIVEXCOMPONENT_UP: *phase = GDK_HARMONY_TOUCH_END; break;
    case OH_NATIVEXCOMPONENT_MOVE: *phase = GDK_HARMONY_TOUCH_UPDATE; break;
    case OH_NATIVEXCOMPONENT_CANCEL: *phase = GDK_HARMONY_TOUCH_CANCEL; break;
    case OH_NATIVEXCOMPONENT_DOWN:
    default: *phase = GDK_HARMONY_TOUCH_BEGIN; break;
    }
}

static void
on_surface_created (OH_NativeXComponent *component, void *window)
{
  g_xcomponent = component;
  g_native_window = window;
  OH_NativeXComponent_GetXComponentSize (component, window,
                                         &g_surface_width, &g_surface_height);

  if (!g_gtk_started)
    {
      g_gtk_started = 1;
      pthread_create (&g_gtk_thread, NULL, gtk_thread_main, NULL);
      pthread_detach (g_gtk_thread);
    }
  else if (g_gtk_ready)
    {
      sync_geometry ();
    }
}

static void
on_surface_changed (OH_NativeXComponent *component, void *window)
{
  g_native_window = window;
  OH_NativeXComponent_GetXComponentSize (component, window,
                                         &g_surface_width, &g_surface_height);
  if (g_gtk_ready)
    sync_geometry ();
}

static void
on_surface_destroyed (OH_NativeXComponent *component, void *window)
{
  g_native_window = NULL;
}

static void
dispatch_touch (OH_NativeXComponent *component, void *window)
{
  OH_NativeXComponent_TouchEvent event;
  GdkDisplay *display = gdk_display_get_default ();
  GdkHarmonyTouchPhase phase;
  uint32_t time_ms;

  if (display == NULL || !GDK_IS_HARMONY_DISPLAY (display))
    return;

  if (OH_NativeXComponent_GetTouchEvent (component, window, &event) != 0)
    return;

  touch_phase (event.type, &phase);
  time_ms = (uint32_t) (event.timeStamp > 100000000000LL
                        ? event.timeStamp / 1000000LL
                        : event.timeStamp);

  gdk_harmony_display_inject_touch (GDK_HARMONY_DISPLAY (display), phase,
                                    event.id, event.x, event.y, time_ms);
}

static guint
mouse_button (OH_NativeXComponent_MouseEventButton button)
{
  switch (button)
    {
    case OH_NATIVEXCOMPONENT_RIGHT_BUTTON: return 3;
    case OH_NATIVEXCOMPONENT_MIDDLE_BUTTON: return 2;
    case OH_NATIVEXCOMPONENT_BACK_BUTTON: return 8;
    case OH_NATIVEXCOMPONENT_FORWARD_BUTTON: return 9;
    case OH_NATIVEXCOMPONENT_LEFT_BUTTON:
    default: return 1;
    }
}

static void
dispatch_mouse (OH_NativeXComponent *component, void *window)
{
  OH_NativeXComponent_MouseEvent event;
  GdkDisplay *display = gdk_display_get_default ();
  GdkHarmonyPointerPhase phase;
  uint32_t time_ms;

  if (display == NULL || !GDK_IS_HARMONY_DISPLAY (display))
    return;

  if (OH_NativeXComponent_GetMouseEvent (component, window, &event) != 0)
    return;

  time_ms = (uint32_t) (event.timestamp > 100000000000LL
                        ? event.timestamp / 1000000LL
                        : event.timestamp);

  switch (event.action)
    {
    case OH_NATIVEXCOMPONENT_MOUSE_PRESS:
      phase = GDK_HARMONY_POINTER_BUTTON_PRESS;
      break;
    case OH_NATIVEXCOMPONENT_MOUSE_RELEASE:
      phase = GDK_HARMONY_POINTER_BUTTON_RELEASE;
      break;
    case OH_NATIVEXCOMPONENT_MOUSE_MOVE:
    default:
      phase = GDK_HARMONY_POINTER_MOTION;
      break;
    }

  gdk_harmony_display_inject_pointer (GDK_HARMONY_DISPLAY (display), phase,
                                      mouse_button (event.button),
                                      event.x, event.y, time_ms);
}

static void
dispatch_key (OH_NativeXComponent *component, void *window, void *keyEvent)
{
  GdkDisplay *display = gdk_display_get_default ();
  OH_NativeXComponent_KeyAction action;
  OH_NativeXComponent_KeyCode code;
  int32_t rc;
  int64_t timestamp = 0;

  if (display == NULL || !GDK_IS_HARMONY_DISPLAY (display))
    return;

  rc = OH_NativeXComponent_GetKeyEventAction (keyEvent, &action);
  if (rc != 0 || action == OH_NATIVEXCOMPONENT_KEY_ACTION_UNKNOWN)
    return;
  rc = OH_NativeXComponent_GetKeyEventCode (keyEvent, &code);
  if (rc != 0)
    return;
  OH_NativeXComponent_GetKeyEventTimestamp (keyEvent, &timestamp);

  gdk_harmony_display_inject_key (GDK_HARMONY_DISPLAY (display),
                                  action == OH_NATIVEXCOMPONENT_KEY_ACTION_DOWN,
                                  (guint) code,
                                  (guint32) (timestamp > 100000000000LL
                                             ? timestamp / 1000000LL
                                             : timestamp));
}

static OH_NativeXComponent_Callback g_callbacks;
static OH_NativeXComponent_MouseEvent_Callback g_mouse_callbacks;

static void
on_key_event (OH_NativeXComponent *component, void *window)
{
  OH_NativeXComponent_KeyEvent *key_event = NULL;

  if (OH_NativeXComponent_GetKeyEvent (component, &key_event) == 0 && key_event != NULL)
    dispatch_key (component, window, key_event);
}

static napi_value
napi_set_dirs (napi_env env, napi_callback_info info)
{
  size_t argc = 2;
  napi_value args[2];
  char resource_dir[1024];
  char files_dir[1024];
  size_t len = 0;

  napi_get_cb_info (env, info, &argc, args, NULL, NULL);
  if (argc < 2)
    return NULL;

  napi_get_value_string_utf8 (env, args[0], resource_dir, sizeof (resource_dir), &len);
  napi_get_value_string_utf8 (env, args[1], files_dir, sizeof (files_dir), &len);

  g_resource_dir = strdup (resource_dir);
  g_files_dir = strdup (files_dir);

  {
    char data_dir[1024];
    char *slot;
    snprintf (data_dir, sizeof (data_dir), "%s", resource_dir);
    slot = strstr (data_dir, "/resfile");
    if (slot != NULL)
      strcpy (slot, "/rawfile/gtk");
    else
      strncat (data_dir, "/rawfile/gtk", sizeof (data_dir) - strlen (data_dir) - 1);
    apply_environment (data_dir, files_dir);
  }

  return NULL;
}

static napi_value
napi_set_density (napi_env env, napi_callback_info info)
{
  size_t argc = 1;
  napi_value arg;
  double density = 1.0;

  napi_get_cb_info (env, info, &argc, &arg, NULL, NULL);
  if (argc >= 1)
    napi_get_value_double (env, arg, &density);
  if (density > 0)
    g_density = density;

  if (g_gtk_ready)
    sync_geometry ();

  return NULL;
}

static napi_value
Init (napi_env env, napi_value exports)
{
  napi_value export_instance = NULL;
  OH_NativeXComponent *native_xcomponent = NULL;
  napi_property_descriptor desc[] = {
    { "setDirs", NULL, napi_set_dirs, NULL, NULL, NULL, napi_default, NULL },
    { "setDensity", NULL, napi_set_density, NULL, NULL, NULL, napi_default, NULL },
  };

  napi_define_properties (env, exports, sizeof (desc) / sizeof (desc[0]), desc);

  if (napi_get_named_property (env, exports, OH_NATIVE_XCOMPONENT_OBJ, &export_instance) == napi_ok &&
      napi_unwrap (env, export_instance, (void **) &native_xcomponent) == napi_ok &&
      native_xcomponent != NULL)
    {
      g_xcomponent = native_xcomponent;

      g_callbacks.OnSurfaceCreated = on_surface_created;
      g_callbacks.OnSurfaceChanged = on_surface_changed;
      g_callbacks.OnSurfaceDestroyed = on_surface_destroyed;
      g_callbacks.DispatchTouchEvent = dispatch_touch;
      OH_NativeXComponent_RegisterCallback (native_xcomponent, &g_callbacks);

      g_mouse_callbacks.DispatchMouseEvent = dispatch_mouse;
      OH_NativeXComponent_RegisterMouseEventCallback (native_xcomponent, &g_mouse_callbacks);

      OH_NativeXComponent_RegisterKeyEventCallback (native_xcomponent, on_key_event);
    }

  return exports;
}

static napi_module demo_module = {
  .nm_version = 1,
  .nm_flags = 0,
  .nm_filename = NULL,
  .nm_register_func = Init,
  .nm_modname = "entry",
  .nm_priv = NULL,
  .reserved = { 0 },
};

__attribute__((constructor)) static void
RegisterEntryModule (void)
{
  napi_module_register (&demo_module);
}