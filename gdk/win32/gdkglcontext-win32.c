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

#include <dwmapi.h>
#include <epoxy/wgl.h>

#ifdef HAVE_EGL
# include <epoxy/egl.h>
#endif

G_DEFINE_ABSTRACT_TYPE (GdkWin32GLContext, gdk_win32_gl_context, GDK_TYPE_GL_CONTEXT)

ATOM
gdk_win32_gl_context_get_class (void)
{
  static ATOM class_atom = 0;

  if (class_atom)
    return class_atom;

  class_atom = RegisterClassExW (&(WNDCLASSEX) {
                                     .cbSize = sizeof (WNDCLASSEX),
                                     .style = CS_HREDRAW | CS_VREDRAW | CS_OWNDC,
                                     .lpfnWndProc = DefWindowProc,
                                     .hInstance = this_module (),
                                     .lpszClassName  = L"GdkWin32GL",
                                 });
  if (class_atom == 0)
    WIN32_API_FAILED ("RegisterClassExW");

  return class_atom;
}

gboolean
gdk_win32_gl_context_surface_attach (GdkDrawContext  *context,
                                     GError         **error)
{
  GdkWin32GLContext *self = GDK_WIN32_GL_CONTEXT (context);
  GdkSurface *surface;
  GdkWin32Display *display;
  IUnknown *dcomp_surface;
  guint width, height;

  surface = gdk_draw_context_get_surface (context);
  display = GDK_WIN32_DISPLAY (gdk_draw_context_get_display (context));
  if (!gdk_win32_display_get_dcomp_device (display))
    {
      g_set_error (error, GDK_GL_ERROR, GDK_GL_ERROR_NOT_AVAILABLE, "OpenGL requires Direct Composition");
      return FALSE;
    }
  

  if (self->use_dcomp_fbo)
    {
      if (self->d3d12_device != NULL)
	  {
        ID3D12CommandList *lists[] = { (ID3D12CommandList *)self->d3d12_command_list };
        ID3D12CommandQueue_ExecuteCommandLists (self->d3d12_command_queue, 1, lists);
        gdk_win32_surface_set_dcomp_content (GDK_WIN32_SURFACE (surface), (IUnknown *)self->swap_chain);
      }
    }
  else
    {
      gdk_draw_context_get_buffer_size (context, &width, &height);
  
      self->handle = CreateWindowExW (0,
                                      MAKEINTRESOURCEW (gdk_win32_gl_context_get_class ()),
                                      NULL,
                                      /* MSDN: We need WS_CLIPCHILDREN and WS_CLIPSIBLINGS for GL Context Creation */
                                      WS_POPUP | WS_CLIPCHILDREN | WS_CLIPSIBLINGS,
                                      0, 0,
                                      width, height,
                                      GDK_SURFACE_HWND (surface),
                                      NULL,
                                      this_module (),
                                      self);
      if (self->handle == NULL)
        {
          DWORD err = GetLastError ();
          gdk_win32_check_hresult (HRESULT_FROM_WIN32 (err), error, "Failed to create rendering window");
          return FALSE;
        }
  
      hr_warn (DwmSetWindowAttribute (self->handle, DWMWA_CLOAK, (BOOL[1]) { true }, sizeof (BOOL)));

      ShowWindow (self->handle, SW_SHOWNOACTIVATE);
      hr_warn (IDCompositionDevice_CreateSurfaceFromHwnd (gdk_win32_display_get_dcomp_device (display),
                                                          self->handle,
                                                          &dcomp_surface));
      gdk_win32_surface_set_dcomp_content (GDK_WIN32_SURFACE (surface), dcomp_surface);
    }

  return TRUE;
}

static void
gdk_win32_gl_context_surface_detach (GdkDrawContext *context)
{
  GdkWin32GLContext *self = GDK_WIN32_GL_CONTEXT (context);
  GdkSurface *surface = gdk_draw_context_get_surface (context);

  if (!GDK_SURFACE_DESTROYED (surface))
    {
      gdk_win32_surface_set_dcomp_content (GDK_WIN32_SURFACE (surface), NULL);

      if (self->handle != NULL && !DestroyWindow (self->handle))
        WIN32_API_FAILED ("DestroyWindow");
      self->handle = NULL;
    }
}

static void
gdk_win32_gl_context_surface_resized (GdkDrawContext *draw_context)
{
  GdkWin32GLContext *self = GDK_WIN32_GL_CONTEXT (draw_context);
  guint width, height;

  if (self->handle)
    {
      gdk_draw_context_get_buffer_size (draw_context, &width, &height);

      API_CALL (SetWindowPos, (self->handle,
                              SWP_NOZORDER_SPECIFIED,
                              0,
                              0,
                              width, height,
                              SWP_NOACTIVATE | SWP_NOMOVE | SWP_NOCOPYBITS | SWP_NOZORDER));
  }

  GDK_DRAW_CONTEXT_CLASS (gdk_win32_gl_context_parent_class)->surface_resized (draw_context);
}

void
gdk_win32_gl_context_frame_teardown_wgl_sync_items (GdkGLContextFrame *glframe)
{
  if (glframe->completion_win32_items != NULL)
    {
      if (glframe->completion_win32_items->wgl_fbo != 0)
        {
          glBindFramebuffer (GL_FRAMEBUFFER, 0);
          glDeleteFramebuffers (1, &glframe->completion_win32_items->wgl_fbo);
          glframe->completion_win32_items->wgl_fbo = 0;
        }
      if (glframe->completion_win32_items->wgl_tex != 0)
        {
          glBindTexture (GL_TEXTURE_2D, 0);
          glDeleteTextures (1, &glframe->completion_win32_items->wgl_tex);
          glframe->completion_win32_items->wgl_tex = 0;
        }
      if (glframe->completion_win32_items->wgl_mem != 0)
	    {
          glDeleteMemoryObjectsEXT (1, &glframe->completion_win32_items->wgl_mem);
          glframe->completion_win32_items->wgl_mem = 0;
        }
    }
}

gboolean
gdk_win32_gl_context_frame_complete_win32_handle_cb (gint         fd,
                                                     GIOCondition condition,
                                                     gpointer     data)
{
  GdkGLContextFrame *glframe = data;
  GdkDrawContextFrame *frame = data;
  GdkWin32GLContext *self = GDK_WIN32_GL_CONTEXT (frame->context);
  uint64_t timestamp;

  timestamp = g_source_get_time_ns (glframe->completion_source);
  glframe->completion_source = NULL;

  if (self->use_dcomp_fbo)
    {
      IDXGISwapChain3_Present (self->swap_chain, 1, 0);
    }
  gdk_win32_gl_context_frame_teardown_wgl_sync_items (glframe);
  gdk_draw_context_frame_gpu_complete (frame, timestamp);

  return G_SOURCE_REMOVE;
}

void
gdk_win32_gl_context_setup_d3d_fence (GdkGLContext *context,
                                      ID3D11Device *d3d11_device,
                                      ID3D12Device *d3d12_device)
{
  GdkWin32GLContext *self = GDK_WIN32_GL_CONTEXT (context);

  if (d3d12_device != NULL)
    {
      self->d3d12_device = d3d12_device;
      ID3D12Device_AddRef (self->d3d12_device);
      hr_warn (ID3D12Device_CreateFence (self->d3d12_device,
                                         0,
                                         D3D12_FENCE_FLAG_SHARED,
                                         &IID_ID3D12Fence,
                                         (void **)&self->d3d12_fence));
    }
  else if (d3d11_device != NULL)
    {
      ID3D11DeviceContext *d3d11_device_ctx;

      ID3D11Device_GetImmediateContext (d3d11_device, &d3d11_device_ctx);
      hr_warn (ID3D11Device_QueryInterface (d3d11_device,
                                            &IID_ID3D11Device5,
                                            (void **)&self->d3d11_device));
      hr_warn (ID3D11DeviceContext_QueryInterface (d3d11_device_ctx,
                                                   &IID_ID3D11DeviceContext4,
                                                   (void **)&self->d3d11_device_ctx));

      if (self->d3d11_device != NULL)
        hr_warn (ID3D11Device5_CreateFence (self->d3d11_device,
                                            0,
                                            D3D11_FENCE_FLAG_SHARED,
                                            &IID_ID3D11Fence,
                                            (void **)&self->d3d11_fence));

       g_win32_clear_com (&d3d11_device_ctx);
    }
}

HANDLE
gdk_win32_gl_context_get_d3d_fence_handle (GdkGLContext *context)
{
  GdkWin32GLContext *self = GDK_WIN32_GL_CONTEXT (context);
  HANDLE h_shared = NULL;

  g_return_val_if_fail (self->d3d12_fence != NULL || self->d3d11_fence != NULL, NULL);

  if (self->d3d12_fence != NULL)
    hr_warn (ID3D12Device_CreateSharedHandle (self->d3d12_device,
                                              (ID3D12DeviceChild *)self->d3d12_fence,
                                              NULL,
                                              GENERIC_ALL,
                                              NULL,
                                              &h_shared));
  else if (self->d3d11_fence != NULL)
      hr_warn (ID3D11Fence_CreateSharedHandle (self->d3d11_fence,
                                               NULL,
                                               GENERIC_ALL,
                                               NULL,
                                               &h_shared));

  return h_shared;
}

static DXGI_SWAP_CHAIN_DESC1
get_dxgi_swap_chain_desc_for_gl_dcomp (guint width, guint height)
{
  return (DXGI_SWAP_CHAIN_DESC1) {
    .Width = width,
    .Height = height,
    .Format = DXGI_FORMAT_B8G8R8A8_UNORM,
    .SampleDesc = { .Count = 1, .Quality = 0 },
    .BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT,
    .BufferCount = NUM_SWAPCHAIN_BACKBUFFERS,
    .SwapEffect = DXGI_SWAP_EFFECT_FLIP_DISCARD,
    .AlphaMode = DXGI_ALPHA_MODE_PREMULTIPLIED
  };
}

static HANDLE
get_texture_handle_d3d11 (GdkGLContext      *context,
                          guint              width,
                          guint              height,
                          GLuint64          *alloc_size)
{
  IDXGIResource1 *dxgi_resource;
  HANDLE h_texture = NULL;
  D3D11_TEXTURE2D_DESC d3d11_desc = {
    .Width = width,
    .Height = height,
    .MipLevels = 1,
    .ArraySize = 1,
    .Format = DXGI_FORMAT_B8G8R8A8_UNORM,
    .SampleDesc.Count = 1,
    .SampleDesc.Quality = 0,
    .Usage = D3D11_USAGE_DEFAULT,
    .BindFlags = D3D11_BIND_RENDER_TARGET |
                 D3D11_BIND_SHADER_RESOURCE,
    .MiscFlags = D3D11_RESOURCE_MISC_SHARED |
                 D3D11_RESOURCE_MISC_SHARED_NTHANDLE,
  };
  UINT64 current_alloc_size = 0;
  unsigned int i;
  GdkWin32GLContext *win32_context = GDK_WIN32_GL_CONTEXT (context);

#define align_up(v,a) (UINT64)(((UINT64)v + (UINT64)a - 1) & ~((UINT64)a - 1))

  /* we try to estimate the allocation size here without D3D12 */
  for (i = 0; i < d3d11_desc.MipLevels; ++ i)
    {
       unsigned int mip_w, mip_h;
       UINT64 aligned_pitch, aligned_height;

       mip_w = max (1u, d3d11_desc.Width >> i);
       mip_h = max (1u, d3d11_desc.Height >> i);

       /* pad pitch to 512 bytes and height to 64-row macro-tiles */
       aligned_pitch = align_up ((UINT64) mip_w * 8, 512);
       aligned_height = align_up (mip_h, 64);

       current_alloc_size += aligned_pitch * aligned_height;
    }
  /* round up to standard 64KB GPU page alignment */
  *alloc_size = align_up (current_alloc_size, 65536);

#undef align_up

  hr_warn (ID3D11Device5_CreateTexture2D (win32_context->d3d11_device,
                                          &d3d11_desc,
                                          NULL,
                                          &win32_context->d3d11_shared_texture));
  ID3D11Texture2D_QueryInterface (win32_context->d3d11_shared_texture, &IID_IDXGIResource1, (void **)&dxgi_resource);
  hr_warn (IDXGIResource1_CreateSharedHandle (dxgi_resource, NULL, GENERIC_ALL, NULL, &h_texture));
  g_win32_clear_com (&dxgi_resource);

  if (win32_context->swap_chain == NULL)
    {
      IDXGIFactory4 *factory = gdk_win32_display_get_dxgi_factory (GDK_WIN32_DISPLAY (gdk_gl_context_get_display (context)));
      IDXGISwapChain1 *swap_chain;
      DXGI_SWAP_CHAIN_DESC1 swap_chain_desc = get_dxgi_swap_chain_desc_for_gl_dcomp (width, height);

      hr_warn (IDXGIFactory4_CreateSwapChainForComposition (factory,
                                                            (IUnknown *)win32_context->d3d11_device,
                                                            &swap_chain_desc,
                                                            NULL,
                                                            &swap_chain));

      hr_warn (IDXGISwapChain1_QueryInterface (swap_chain, &IID_IDXGISwapChain3, (void **)&win32_context->swap_chain));
      IDXGISwapChain1_Release (swap_chain);
    }

  return h_texture;
}

static HANDLE
get_texture_handle_d3d12 (GdkGLContext *context,
                          guint         width,
                          guint         height,
                          GLuint64     *alloc_size)
{
  HANDLE h_texture = NULL;
  D3D12_RESOURCE_ALLOCATION_INFO alloc_info = {0};
  D3D12_RESOURCE_DESC d3d12_resource_desc = {
    .Dimension = D3D12_RESOURCE_DIMENSION_TEXTURE2D,
    .Width = width,
    .Height = height,
    .DepthOrArraySize = 1,
    .MipLevels = 1,
    .Format = DXGI_FORMAT_B8G8R8A8_UNORM,
    .SampleDesc.Count = 1,
    .Layout = D3D12_TEXTURE_LAYOUT_UNKNOWN,
    .Flags = D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET |
             D3D12_RESOURCE_FLAG_ALLOW_SIMULTANEOUS_ACCESS,
  };

  GdkWin32GLContext *self = GDK_WIN32_GL_CONTEXT (context);
  int i;

  hr_warn (ID3D12Device_CreateCommittedResource (self->d3d12_device,
                                                 (& (D3D12_HEAP_PROPERTIES) {
                                                   .Type = D3D12_HEAP_TYPE_DEFAULT,
                                                 }),
                                                 D3D12_HEAP_FLAG_SHARED,
                                                 &d3d12_resource_desc,
                                                 D3D12_RESOURCE_STATE_COMMON,
                                                 NULL,
                                                 &IID_ID3D12Resource,
                                                 (void **) &self->d3d12_shared_texture));
  ID3D12Device_GetResourceAllocationInfo (self->d3d12_device, &alloc_info, 0, 1, &d3d12_resource_desc);
  if (alloc_info.SizeInBytes != UINT64_MAX)
    *alloc_size = alloc_info.SizeInBytes;

  ID3D12Device_CreateSharedHandle (self->d3d12_device,
                                   (ID3D12DeviceChild *) self->d3d12_shared_texture,
                                   NULL,
                                   GENERIC_ALL,
                                   NULL,
                                   &h_texture);

  if (self->swap_chain == NULL)
    {
      IDXGIFactory4 *factory = gdk_win32_display_get_dxgi_factory (GDK_WIN32_DISPLAY (gdk_gl_context_get_display (context)));
      IDXGISwapChain1 *swap_chain;
      DXGI_SWAP_CHAIN_DESC1 swap_chain_desc = get_dxgi_swap_chain_desc_for_gl_dcomp (width, height);

      hr_warn (IDXGIFactory4_CreateSwapChainForComposition (factory,
                                                            (IUnknown *)self->d3d12_command_queue,
                                                            &swap_chain_desc,
                                                            NULL,
                                                            &swap_chain));

      hr_warn (IDXGISwapChain1_QueryInterface (swap_chain, &IID_IDXGISwapChain3, (void **)&self->swap_chain));
      IDXGISwapChain1_Release (swap_chain);
    }

  for (i = 0; i < NUM_SWAPCHAIN_BACKBUFFERS; i ++)
    hr_warn (IDXGISwapChain3_GetBuffer (self->swap_chain, i, &IID_ID3D12Resource, (void **)&self->back_buffers[i]));

  return h_texture;
}

HANDLE
gdk_win32_gl_context_frame_get_texture_handle (GdkGLContext      *context,
                                               guint              width,
                                               guint              height,
                                               GLuint64          *alloc_size)
{
  HANDLE h_texture = NULL;
  GdkWin32GLContext *win32_context = GDK_WIN32_GL_CONTEXT (context);

  if (win32_context->d3d12_fence != NULL)
    h_texture = get_texture_handle_d3d12 (context, width, height, alloc_size);
  else if (win32_context->d3d11_fence != NULL)
    h_texture = get_texture_handle_d3d11 (context, width, height, alloc_size);

  return h_texture;
}

static void
gdk_win32_gl_context_finalize_frame (GdkDrawContext      *draw_context,
                                     GdkDrawContextFrame *frame)
{
  GdkGLContextFrame *glframe = (GdkGLContextFrame *) frame;

  gdk_win32_gl_context_frame_teardown_wgl_sync_items (glframe);

  GDK_DRAW_CONTEXT_CLASS (gdk_win32_gl_context_parent_class)->finalize_frame (draw_context, frame);
}

gboolean
gdk_win32_gl_context_check_device_luid (GdkGLContext *context)
{
  GdkWin32GLContext *self = GDK_WIN32_GL_CONTEXT (context);
  LUID gl_luid, d3d_luid;

  g_return_val_if_fail ((self->d3d12_device != NULL || self->d3d11_device != NULL), FALSE);

  glGetUnsignedBytevEXT (GL_DEVICE_LUID_EXT, (GLubyte*)&gl_luid);

  if (self->d3d12_device != NULL)
    ID3D12Device_GetAdapterLuid (self->d3d12_device, &d3d_luid);
  else if (self->d3d11_device != NULL)
    {
      IDXGIDevice *dxgi_device;
      IDXGIAdapter *dxgi_adapter;
      DXGI_ADAPTER_DESC adapter_desc;

      hr_warn (ID3D11Device5_QueryInterface (self->d3d11_device, &IID_IDXGIDevice, (void **)&dxgi_device));
      hr_warn (IDXGIDevice_GetAdapter (dxgi_device, &dxgi_adapter));
      hr_warn (IDXGIAdapter_GetDesc (dxgi_adapter, &adapter_desc));

      d3d_luid = adapter_desc.AdapterLuid;

      g_win32_clear_com (&dxgi_adapter);
      g_win32_clear_com (&dxgi_device);
    }

  return (memcmp (&d3d_luid, &gl_luid, sizeof (LUID)) == 0);
}

static void
gdk_win32_gl_context_dispose (GObject *object)
{
  GdkWin32GLContext *self = GDK_WIN32_GL_CONTEXT (object);
  int i = 0;

  for (i = 0; i < NUM_SWAPCHAIN_BACKBUFFERS; i++)
    g_win32_clear_com (&self->back_buffers[i]);

  g_win32_clear_com (&self->swap_chain);
  g_win32_clear_com (&self->d3d12_command_list);
  g_win32_clear_com (&self->d3d12_command_alloc);
  g_win32_clear_com (&self->d3d12_command_queue);
  g_win32_clear_com (&self->d3d12_fence);
  g_win32_clear_com (&self->d3d12_shared_texture);
  g_win32_clear_com (&self->d3d12_device);
  g_win32_clear_com (&self->d3d11_fence);
  g_win32_clear_com (&self->d3d11_shared_texture);
  g_win32_clear_com (&self->d3d11_device_ctx);
  g_win32_clear_com (&self->d3d11_device);

  G_OBJECT_CLASS (gdk_win32_gl_context_parent_class)->dispose (object);
}

static void
gdk_win32_gl_context_class_init (GdkWin32GLContextClass *klass)
{
  GdkDrawContextClass *draw_context_class = GDK_DRAW_CONTEXT_CLASS (klass);
  GObjectClass *gobject_class = G_OBJECT_CLASS (klass);

  draw_context_class->surface_attach = gdk_win32_gl_context_surface_attach;
  draw_context_class->surface_detach = gdk_win32_gl_context_surface_detach;
  draw_context_class->surface_resized = gdk_win32_gl_context_surface_resized;
  draw_context_class->finalize_frame = gdk_win32_gl_context_finalize_frame;

  gobject_class->dispose = gdk_win32_gl_context_dispose;
}

static void
gdk_win32_gl_context_init (GdkWin32GLContext *self)
{
}
