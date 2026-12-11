/* GDK - The GIMP Drawing Kit
 *
 * gdkglcontext-win32.c: Win32 specific OpenGL wrappers
 *
 * Copyright © 2014 Emmanuele Bassi
 * Copyright © 2014 Alexander Larsson
 * Copyright © 2014 Chun-wei Fan
 *
 * This library is free software; you can redistribute it and/or
 * modify it under the terms of the GNU Library General Public
 * License as published by the Free Software Foundation; either
 * version 2 of the License, or (at your option) any later version.
 *
 * This library is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 * Library General Public License for more details.
 *
 * You should have received a copy of the GNU Library General Public
 * License along with this library. If not, see <http://www.gnu.org/licenses/>.
 */

#include "config.h"

#include "gdkprivate-win32.h"
#include "gdksurface-win32.h"
#include "gdkglcontext-win32.h"
#include "gdkdisplay-win32.h"

#include "gdkwin32display.h"
#include "gdkwin32glcontext.h"
#include "gdkwin32misc.h"
#include "gdkwin32surface.h"

#include "gdkglcontext.h"
#include "gdksurface.h"
#include <glib/gi18n-lib.h>

#include <cairo.h>
#include <epoxy/egl.h>

#ifndef EGL_D3D11_DEVICE_ANGLE
#define EGL_D3D11_DEVICE_ANGLE 0x33a1
#endif

struct _GdkWin32GLContextEGL
{
  GdkWin32GLContext parent_instance;
};

typedef struct _GdkWin32GLContextClass    GdkWin32GLContextEGLClass;

G_DEFINE_TYPE (GdkWin32GLContextEGL, gdk_win32_gl_context_egl, GDK_TYPE_WIN32_GL_CONTEXT)

static gboolean
gdk_win32_gl_context_egl_surface_attach (GdkDrawContext  *context,
                                         GError         **error)
{
  if (!GDK_DRAW_CONTEXT_CLASS (gdk_win32_gl_context_egl_parent_class)->surface_attach (context, error))
    return FALSE;

  gdk_gl_context_set_egl_native_window (GDK_GL_CONTEXT (context), 
                                        GDK_WIN32_GL_CONTEXT (context)->handle);

  return TRUE;
}

void
gdk_win32_gl_context_frame_egl_completion (GdkGLContextFrame *glframe)
{
  GdkDrawContextFrame *frame = (GdkDrawContextFrame *) glframe;
  GdkWin32Display *display_win32 = GDK_WIN32_DISPLAY (gdk_draw_context_get_display (frame->context));
  GdkWin32GLContext *win32_ctx = GDK_WIN32_GL_CONTEXT (frame->context);

  if (display_win32->gl_signal_handle != INVALID_HANDLE_VALUE &&
      win32_ctx->d3d11_fence != NULL)
    {
      glFlush ();
      display_win32->target_value ++;
      ID3D11DeviceContext4_Signal (win32_ctx->d3d11_device_ctx,
                                   win32_ctx->d3d11_fence,
                                   display_win32->target_value);

      if (ID3D11Fence_GetCompletedValue (win32_ctx->d3d11_fence) <
          display_win32->target_value)
        {
          if (SUCCEEDED (ID3D11Fence_SetEventOnCompletion (win32_ctx->d3d11_fence,
                                                           display_win32->target_value,
                                                           display_win32->gl_signal_handle)))
            {
              glframe->completion_source = gdk_win32_handle_source_new (display_win32->gl_signal_handle,
                                                                        GDK_WIN32_GL_COMPLETION_HANDLE_EVENTS);
              g_source_set_callback (glframe->completion_source,
                                     (GSourceFunc) gdk_win32_gl_context_frame_complete_win32_handle_cb,
                                     glframe,
                                     NULL);
              g_source_set_static_name (glframe->completion_source, "[gtk] gdk_gl_context_gpu_complete_egl");
              g_source_attach (glframe->completion_source, NULL);
              g_source_unref (glframe->completion_source);
            }
        }
    }
}

static GdkGLAPI
gdk_win32_gl_context_egl_realize (GdkGLContext  *context,
                                  GError       **error)
{
  GdkGLAPI result = GDK_GL_CONTEXT_CLASS (gdk_win32_gl_context_egl_parent_class)->realize (context, error);

  if (result != 0)
    {
      EGLAttrib value = 0;
      EGLAttrib d3d11_device_attrib = 0;
      EGLDeviceEXT egl_device;
      ID3D11Device *d3d11_device;
      GdkWin32Display *display_win32 = GDK_WIN32_DISPLAY (gdk_gl_context_get_display (context));
      EGLDisplay egl_display = gdk_display_get_egl_display (GDK_DISPLAY (display_win32));

      if (display_win32->gl_signal_handle == INVALID_HANDLE_VALUE)
        return result;

      eglQueryDisplayAttribEXT (egl_display, EGL_DEVICE_EXT, &value);
      egl_device = (EGLDeviceEXT)value;
      if (!eglQueryDeviceAttribEXT(egl_device, EGL_D3D11_DEVICE_ANGLE, &d3d11_device_attrib))
        return result;

      d3d11_device = (ID3D11Device *) d3d11_device_attrib;
      gdk_win32_gl_context_setup_d3d_fence (context, d3d11_device, NULL);
    }

  return result;
}

static void
gdk_win32_gl_context_egl_class_init (GdkWin32GLContextClass *klass)
{
  GdkGLContextClass *context_class = GDK_GL_CONTEXT_CLASS(klass);
  GdkDrawContextClass *draw_context_class = GDK_DRAW_CONTEXT_CLASS (klass);

  context_class->backend_type = GDK_GL_EGL;
  context_class->realize = gdk_win32_gl_context_egl_realize;
  draw_context_class->surface_attach = gdk_win32_gl_context_egl_surface_attach;
}

static void
gdk_win32_gl_context_egl_init (GdkWin32GLContextEGL *egl_context)
{
}
