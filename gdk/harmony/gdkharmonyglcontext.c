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

#include <string.h>

#include <epoxy/egl.h>
#include <epoxy/gl.h>
#include <cairo.h>

#include "gdkdrawcontextprivate.h"
#include "gdkglcontextprivate.h"
#include "gdkglversionprivate.h"

#include "gdkharmonyglcontext-private.h"
#include "gdkharmonydisplay-private.h"
#include "gdkharmonysurface-private.h"

/* Rendering is done into an offscreen pbuffer. The native window stays on
 * the CPU producer path (RequestBuffer/FlushBuffer), shared with the cairo
 * renderer, and the GL frame is read back into the surface backing image
 * before being composited. This keeps the native window buffer queue owned
 * by a single producer and lets popups composite over GL content. */
struct _GdkHarmonyGLContext
{
  GdkGLContext parent_instance;

  EGLDisplay egl_display;
  EGLConfig egl_config;
  EGLContext egl_context;
  EGLSurface egl_surface;

  int width;
  int height;
  gboolean realized;
};

struct _GdkHarmonyGLContextClass
{
  GdkGLContextClass parent_class;
};

G_DEFINE_TYPE (GdkHarmonyGLContext, gdk_harmony_gl_context, GDK_TYPE_GL_CONTEXT)

static gboolean
gdk_harmony_gl_context_create_surface (GdkHarmonyGLContext *self,
                                       int width,
                                       int height)
{
  const EGLint attribs[] = {
    EGL_WIDTH, MAX (width, 1),
    EGL_HEIGHT, MAX (height, 1),
    EGL_NONE
  };

  if (self->egl_surface != EGL_NO_SURFACE)
    {
      eglDestroySurface (self->egl_display, self->egl_surface);
      self->egl_surface = EGL_NO_SURFACE;
    }

  self->egl_surface = eglCreatePbufferSurface (self->egl_display, self->egl_config, attribs);
  if (self->egl_surface == EGL_NO_SURFACE)
    return FALSE;

  self->width = width;
  self->height = height;

  return TRUE;
}

static EGLConfig
choose_egl_config (EGLDisplay display)
{
  const EGLint attribs[] = {
    EGL_SURFACE_TYPE, EGL_PBUFFER_BIT,
    EGL_RENDERABLE_TYPE, EGL_OPENGL_ES3_BIT,
    EGL_RED_SIZE, 8,
    EGL_GREEN_SIZE, 8,
    EGL_BLUE_SIZE, 8,
    EGL_ALPHA_SIZE, 8,
    EGL_DEPTH_SIZE, 0,
    EGL_STENCIL_SIZE, 0,
    EGL_NONE
  };
  const EGLint fallback_attribs[] = {
    EGL_SURFACE_TYPE, EGL_PBUFFER_BIT,
    EGL_RENDERABLE_TYPE, EGL_OPENGL_ES2_BIT,
    EGL_RED_SIZE, 8,
    EGL_GREEN_SIZE, 8,
    EGL_BLUE_SIZE, 8,
    EGL_ALPHA_SIZE, 8,
    EGL_NONE
  };
  EGLConfig config = NULL;
  EGLint n_configs = 0;

  if (eglChooseConfig (display, attribs, &config, 1, &n_configs) && n_configs > 0)
    return config;

  if (eglChooseConfig (display, fallback_attribs, &config, 1, &n_configs) && n_configs > 0)
    return config;

  return NULL;
}

static GdkGLAPI
gdk_harmony_gl_context_realize (GdkGLContext *context,
                                GError **error)
{
  GdkHarmonyGLContext *self = GDK_HARMONY_GL_CONTEXT (context);
  GdkDisplay *display = gdk_draw_context_get_display (GDK_DRAW_CONTEXT (context));
  GdkSurface *surface = gdk_draw_context_get_surface (GDK_DRAW_CONTEXT (context));
  EGLDisplay egl_display;
  EGLConfig egl_config;
  EGLContext egl_context;
  EGLContext shared = EGL_NO_CONTEXT;
  EGLint major = 0, minor = 0;
  EGLint attribs[8];
  int es_version = 3;
  int i = 0;
  int width = 1;
  int height = 1;

  egl_display = eglGetDisplay ((EGLNativeDisplayType) EGL_DEFAULT_DISPLAY);
  if (egl_display == EGL_NO_DISPLAY)
    {
      g_set_error_literal (error, GDK_GL_ERROR, GDK_GL_ERROR_NOT_AVAILABLE,
                           "Failed to get the default EGL display");
      return 0;
    }

  if (!eglInitialize (egl_display, &major, &minor))
    {
      g_set_error_literal (error, GDK_GL_ERROR, GDK_GL_ERROR_NOT_AVAILABLE,
                           "Failed to initialize the EGL display");
      return 0;
    }

  egl_config = choose_egl_config (egl_display);
  if (egl_config == NULL)
    {
      g_set_error_literal (error, GDK_GL_ERROR, GDK_GL_ERROR_NOT_AVAILABLE,
                           "No suitable EGL pbuffer configuration");
      return 0;
    }

  eglBindAPI (EGL_OPENGL_ES_API);

  if (surface != NULL)
    {
      GdkGLContext *share = gdk_display_get_gl_context (display);

      if (share != NULL && share != context && GDK_IS_HARMONY_GL_CONTEXT (share))
        shared = GDK_HARMONY_GL_CONTEXT (share)->egl_context;

      width = MAX (1, (int) (surface->width * gdk_surface_get_scale (surface) + 0.5));
      height = MAX (1, (int) (surface->height * gdk_surface_get_scale (surface) + 0.5));
    }

  attribs[i++] = EGL_CONTEXT_CLIENT_VERSION;
  attribs[i++] = es_version;
  attribs[i++] = EGL_NONE;
  egl_context = eglCreateContext (egl_display, egl_config, shared, attribs);
  if (egl_context == EGL_NO_CONTEXT)
    {
      es_version = 2;
      attribs[1] = es_version;
      egl_context = eglCreateContext (egl_display, egl_config, EGL_NO_CONTEXT, attribs);
      if (egl_context == EGL_NO_CONTEXT)
        {
          g_set_error (error, GDK_GL_ERROR, GDK_GL_ERROR_NOT_AVAILABLE,
                       "Failed to create an EGL context (error 0x%x)", eglGetError ());
          return 0;
        }
    }

  self->egl_display = egl_display;
  self->egl_config = egl_config;
  self->egl_context = egl_context;
  self->egl_surface = EGL_NO_SURFACE;

  if (!gdk_harmony_gl_context_create_surface (self, width, height))
    {
      g_set_error (error, GDK_GL_ERROR, GDK_GL_ERROR_NOT_AVAILABLE,
                   "Failed to create an EGL pbuffer surface (error 0x%x)", eglGetError ());
      eglDestroyContext (egl_display, egl_context);
      self->egl_context = EGL_NO_CONTEXT;
      return 0;
    }

  {
    GdkGLVersion version = GDK_GL_VERSION_INIT (es_version, 0);

    gdk_gl_context_set_use_es (context, TRUE);
    gdk_gl_context_set_version (context, &version);
  }

  self->realized = TRUE;

  return GDK_GL_API_GLES;
}

static gboolean
gdk_harmony_gl_context_make_current (GdkGLContext *context,
                                     gboolean surfaceless)
{
  GdkHarmonyGLContext *self = GDK_HARMONY_GL_CONTEXT (context);
  EGLBoolean ok;

  if (!self->realized)
    return FALSE;

  if (surfaceless)
    {
      ok = eglMakeCurrent (self->egl_display, EGL_NO_SURFACE, EGL_NO_SURFACE,
                           self->egl_context);
      if (!ok)
        ok = eglMakeCurrent (self->egl_display, self->egl_surface, self->egl_surface,
                             self->egl_context);
    }
  else
    {
      ok = eglMakeCurrent (self->egl_display, self->egl_surface, self->egl_surface,
                           self->egl_context);
    }

  return ok;
}

static gboolean
gdk_harmony_gl_context_clear_current (GdkGLContext *context)
{
  GdkHarmonyGLContext *self = GDK_HARMONY_GL_CONTEXT (context);

  if (!self->realized)
    return FALSE;

  if (eglGetCurrentContext () != self->egl_context)
    return TRUE;

  return eglMakeCurrent (self->egl_display, EGL_NO_SURFACE, EGL_NO_SURFACE,
                         EGL_NO_CONTEXT);
}

static gboolean
gdk_harmony_gl_context_is_current (GdkGLContext *context)
{
  GdkHarmonyGLContext *self = GDK_HARMONY_GL_CONTEXT (context);

  return self->realized && eglGetCurrentContext () == self->egl_context;
}

static void
gdk_harmony_gl_context_surface_resized (GdkDrawContext *draw_context)
{
  GdkHarmonyGLContext *self = GDK_HARMONY_GL_CONTEXT (draw_context);
  GdkSurface *surface = gdk_draw_context_get_surface (draw_context);
  int width, height;

  if (!self->realized || surface == NULL)
    return;

  width = MAX (1, (int) (surface->width * gdk_surface_get_scale (surface) + 0.5));
  height = MAX (1, (int) (surface->height * gdk_surface_get_scale (surface) + 0.5));

  if (width == self->width && height == self->height)
    return;

  gdk_gl_context_clear_current_if_surface (surface);
  gdk_harmony_gl_context_create_surface (self, width, height);
}

static void
gdk_harmony_gl_context_begin_frame (GdkDrawContext *draw_context,
                                    GdkDrawContextFrame *frame,
                                    gpointer context_data)
{
  GdkHarmonyGLContext *self = GDK_HARMONY_GL_CONTEXT (draw_context);
  GdkSurface *surface = gdk_draw_context_get_surface (draw_context);

  GDK_DRAW_CONTEXT_CLASS (gdk_harmony_gl_context_parent_class)->begin_frame (draw_context,
                                                                             frame,
                                                                             context_data);

  if (!self->realized || surface == NULL)
    return;

  gdk_gl_context_make_current (GDK_GL_CONTEXT (self));
}

static void
gdk_harmony_gl_context_end_frame (GdkDrawContext *draw_context,
                                  GdkDrawContextFrame *frame,
                                  gpointer context_data)
{
  GdkHarmonyGLContext *self = GDK_HARMONY_GL_CONTEXT (draw_context);
  GdkSurface *surface = gdk_draw_context_get_surface (draw_context);
  GdkHarmonySurface *surface_impl;
  GdkDisplay *display;
  guint width, height;
  cairo_surface_t *buffer;
  unsigned char *pixels;
  int stride;
  int row, col;

  if (!self->realized || surface == NULL)
    return;

  surface_impl = GDK_HARMONY_SURFACE (surface);
  display = gdk_draw_context_get_display (draw_context);

  gdk_draw_context_get_buffer_size (draw_context, &width, &height);
  if (width == 0 || height == 0)
    return;

  if ((int) width != self->width || (int) height != self->height)
    gdk_harmony_gl_context_create_surface (self, width, height);

  gdk_gl_context_make_current (GDK_GL_CONTEXT (self));

  buffer = _gdk_harmony_surface_ensure_buffer (surface_impl, width, height);
  if (buffer == NULL)
    return;

  pixels = g_malloc ((gsize) width * height * 4);
  glPixelStorei (GL_PACK_ALIGNMENT, 1);
  glReadPixels (0, 0, width, height, GL_RGBA, GL_UNSIGNED_BYTE, pixels);

  cairo_surface_flush (buffer);
  {
    unsigned char *dst_base = cairo_image_surface_get_data (buffer);
    stride = cairo_image_surface_get_stride (buffer);

    for (row = 0; row < (int) height; row++)
      {
        const unsigned char *src = pixels + (gsize) (height - 1 - row) * width * 4;
        unsigned char *dst = dst_base + (gsize) row * stride;

        for (col = 0; col < (int) width; col++)
          {
            dst[col * 4 + 0] = src[col * 4 + 2];
            dst[col * 4 + 1] = src[col * 4 + 1];
            dst[col * 4 + 2] = src[col * 4 + 0];
            dst[col * 4 + 3] = src[col * 4 + 3];
          }
      }
  }
  cairo_surface_mark_dirty (buffer);
  g_free (pixels);

  gdk_draw_context_frame_gpu_complete (frame, g_get_monotonic_time () * 1000);
  _gdk_harmony_display_schedule_present (GDK_HARMONY_DISPLAY (display));
}

static void
gdk_harmony_gl_context_finalize (GObject *object)
{
  GdkHarmonyGLContext *self = GDK_HARMONY_GL_CONTEXT (object);

  if (self->realized)
    {
      if (eglGetCurrentContext () == self->egl_context)
        eglMakeCurrent (self->egl_display, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT);
      if (self->egl_surface != EGL_NO_SURFACE)
        eglDestroySurface (self->egl_display, self->egl_surface);
      if (self->egl_context != EGL_NO_CONTEXT)
        eglDestroyContext (self->egl_display, self->egl_context);
      self->egl_surface = EGL_NO_SURFACE;
      self->egl_context = EGL_NO_CONTEXT;
    }

  G_OBJECT_CLASS (gdk_harmony_gl_context_parent_class)->finalize (object);
}

static void
gdk_harmony_gl_context_class_init (GdkHarmonyGLContextClass *klass)
{
  GObjectClass *object_class = G_OBJECT_CLASS (klass);
  GdkDrawContextClass *draw_context_class = GDK_DRAW_CONTEXT_CLASS (klass);
  GdkGLContextClass *gl_context_class = GDK_GL_CONTEXT_CLASS (klass);

  object_class->finalize = gdk_harmony_gl_context_finalize;

  draw_context_class->begin_frame = gdk_harmony_gl_context_begin_frame;
  draw_context_class->end_frame = gdk_harmony_gl_context_end_frame;
  draw_context_class->surface_resized = gdk_harmony_gl_context_surface_resized;

  gl_context_class->backend_type = GDK_GL_EGL;
  gl_context_class->realize = gdk_harmony_gl_context_realize;
  gl_context_class->make_current = gdk_harmony_gl_context_make_current;
  gl_context_class->clear_current = gdk_harmony_gl_context_clear_current;
  gl_context_class->is_current = gdk_harmony_gl_context_is_current;
}

static void
gdk_harmony_gl_context_init (GdkHarmonyGLContext *self)
{
  self->egl_display = EGL_NO_DISPLAY;
  self->egl_context = EGL_NO_CONTEXT;
  self->egl_surface = EGL_NO_SURFACE;
}