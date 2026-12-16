/* GDK - The GIMP Drawing Kit
 *
 * gdkglcontext-win32.h: Private Win32 specific OpenGL wrappers
 *
 * Copyright © 2014 Chun-wei Fan
 *
 * This library is free software; you can redistribute it and/or
 * modify it under the terms of the GNU Library General Public
 * License as published by the Free Software Foundation; either
 * version 2 of the License, or (at your option) any later version.
 *
 * This library is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the GNU
 * Library General Public License for more details.
 *
 * You should have received a copy of the GNU Library General Public
 * License along with this library. If not, see <http://www.gnu.org/licenses/>.
 */

#pragma once

#ifndef DONT_INCLUDE_LIBEPOXY
#ifdef GDK_WINDOWING_WIN32
/* epoxy needs this, see https://github.com/anholt/libepoxy/issues/299 */
#include <windows.h>
#endif
#include <epoxy/gl.h>
#include <epoxy/wgl.h>

#ifdef HAVE_EGL
# include <epoxy/egl.h>
#endif

#include "gdkglcontextprivate.h"
#include "gdkdisplayprivate.h"
#include "gdksurface.h"
#else
# define WIN32_LEAN_AND_MEAN
# include <windows.h>
# include <GL/gl.h>

# include <glib.h>
#endif

#define GDK_WIN32_GL_COMPLETION_HANDLE_EVENTS G_IO_IN

G_BEGIN_DECLS

#ifndef DONT_INCLUDE_LIBEPOXY

#define GDK_WIN32_GL_CONTEXT_CLASS(klass)         (G_TYPE_CHECK_CLASS_CAST ((klass), GDK_TYPE_WIN32_GL_CONTEXT, GdkWin32GLContextClass))
#define GDK_WIN32_GL_CONTEXT_GET_CLASS(obj)       (G_TYPE_INSTANCE_GET_CLASS ((obj), GDK_TYPE_WIN32_GL_CONTEXT, GdkWin32GLContextClass))
#define GDK_WIN32_IS_GL_CONTEXT_CLASS(klass)      (G_TYPE_CHECK_CLASS_TYPE ((klass), GDK_TYPE_WIN32_GL_CONTEXT))

#define NUM_SWAPCHAIN_BACKBUFFERS 2

struct _GdkWin32GLContext
{
  GdkGLContext parent_instance;

  HWND handle;
  ID3D11Device5 *d3d11_device;
  ID3D11DeviceContext4 *d3d11_device_ctx;
  ID3D11Fence *d3d11_fence;
  ID3D12Device *d3d12_device;
  ID3D12Fence *d3d12_fence;
  gboolean d3d_fence_setup;

  /* WGL-only items */
  ID3D11Texture2D *d3d11_shared_texture;
  ID3D12Resource *d3d12_shared_texture;
  ID3D12GraphicsCommandList *d3d12_command_list;
  ID3D12CommandQueue *d3d12_command_queue;
  ID3D12CommandAllocator *d3d12_command_alloc;
  ID3D12Resource         *back_buffers[NUM_SWAPCHAIN_BACKBUFFERS];
  IDXGISwapChain3 *swap_chain;
  GLuint wgl_semaphore;
  HANDLE h_texture;
  GdkGLContextFrameWin32Items *completion_win32_items;
  guint use_dcomp_fbo : 1;
};

struct _GdkWin32GLContextClass
{
  GdkGLContextClass parent_class;
};

struct _GdkGLContextFrameWin32Items
{
  guint frame_in_progress : 1;

  /* WGL-only items */
  GLuint wgl_mem;
  GLuint wgl_tex;
  GLuint wgl_fbo;
};

ATOM            gdk_win32_gl_context_get_class          (void);

/* WGL */
#define GDK_TYPE_WIN32_GL_CONTEXT_WGL     (gdk_win32_gl_context_wgl_get_type())
#define GDK_WIN32_GL_CONTEXT_WGL(obj)     (G_TYPE_CHECK_INSTANCE_CAST ((obj), GDK_TYPE_WIN32_GL_CONTEXT_WGL, GdkWin32GLContextWGL))
#define GDK_IS_WIN32_GL_CONTEXT_WGL(obj)  (G_TYPE_CHECK_INSTANCE_TYPE ((obj), GDK_TYPE_WIN32_GL_CONTEXT_WGL))

typedef struct _GdkWin32GLContextWGL      GdkWin32GLContextWGL;

GdkGLContext *  gdk_win32_display_init_wgl              (GdkDisplay             *display,
                                                         GError                **error);

GType           gdk_win32_gl_context_wgl_get_type       (void);

/* EGL */
#define GDK_TYPE_WIN32_GL_CONTEXT_EGL     (gdk_win32_gl_context_egl_get_type())
#define GDK_WIN32_GL_CONTEXT_EGL(obj)     (G_TYPE_CHECK_INSTANCE_CAST ((obj), GDK_TYPE_WIN32_GL_CONTEXT_EGL, GdkWin32GLContextEGL))
#define GDK_IS_WIN32_GL_CONTEXT_EGL(obj)  (G_TYPE_CHECK_INSTANCE_TYPE ((obj), GDK_TYPE_WIN32_GL_CONTEXT_EGL))

typedef struct _GdkWin32GLContextEGL      GdkWin32GLContextEGL;

GType     gdk_win32_gl_context_egl_get_type         (void);

void      gdk_win32_gl_context_frame_egl_completion (GdkGLContextFrame *glframe);

void      gdk_win32_gl_context_setup_d3d_fence      (GdkGLContext *context,
                                                     ID3D11Device *d3d11_device,
                                                     ID3D12Device *d3d12_device);

gboolean  gdk_win32_gl_context_check_device_luid    (GdkGLContext *context);
HANDLE    gdk_win32_gl_context_get_d3d_fence_handle (GdkGLContext *context);

HANDLE    gdk_win32_gl_context_frame_get_texture_handle (GdkGLContext      *context,
                                                         guint              width,
                                                         guint              height,
                                                         GLuint64          *alloc_size);

void      gdk_win32_gl_context_frame_teardown_wgl_sync_items (GdkGLContextFrame *glframe);

#endif /* !DONT_INCLUDE_LIBEPOXY */

HGLRC     gdk_win32_private_wglGetCurrentContext (void);
BOOL      gdk_win32_private_wglMakeCurrent       (HDC hdc,
                                                  HGLRC hglrc);
void      gdk_win32_private_wglDeleteContext     (HGLRC hglrc);

gboolean  gdk_win32_gl_context_frame_complete_win32_handle_cb (gint         fd,
                                                               GIOCondition condition,
                                                               gpointer     data);

G_END_DECLS

