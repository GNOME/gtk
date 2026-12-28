/*
 * Copyright (c) 2026 The GTK Team
 * SPDX-License-Identifier: LGPL-2.1-or-later
 *
 * In-memory simulation of the native window buffer queue. The harmony GDK
 * backend writes a full frame into the mapped buffer and flushes it; the
 * simbox harness reads the pixels back to produce a screenshot.
 */
#include <stdarg.h>
#include <stdlib.h>
#include <string.h>

#include "native_window/external_window.h"
#include "native_buffer/native_buffer.h"

struct OH_NativeBuffer
{
  unsigned char *data;
};

struct OHNativeWindowBuffer
{
  struct OH_NativeBuffer native;
  BufferHandle handle;
};

struct OHNativeWindow
{
  int width;
  int height;
  int format;
  uint64_t usage;
  unsigned char *pixels;
  OHNativeWindowBuffer buffer;
};

static void
harmony_simbox_alloc (OHNativeWindow *window, int width, int height)
{
  size_t size = (size_t) width * height * 4;

  free (window->pixels);
  window->pixels = calloc (1, size > 0 ? size : 4);
  window->width = width;
  window->height = height;
  window->buffer.native.data = window->pixels;
  window->buffer.handle.fd = -1;
  window->buffer.handle.width = width;
  window->buffer.handle.height = height;
  window->buffer.handle.stride = width * 4;
  window->buffer.handle.format = window->format;
  window->buffer.handle.size = (int32_t) size;
  window->buffer.handle.usage = window->usage;
  window->buffer.handle.virAddr = window->pixels;
  window->buffer.handle.key = -1;
  window->buffer.handle.phyAddr = 0;
  window->buffer.handle.reserveFds = 0;
  window->buffer.handle.reserveInts = 0;
}

OHNativeWindow *
harmony_simbox_window_new (int width, int height)
{
  OHNativeWindow *window = calloc (1, sizeof (OHNativeWindow));

  window->format = NATIVEBUFFER_PIXEL_FMT_BGRA_8888;
  harmony_simbox_alloc (window, width, height);
  return window;
}

void
harmony_simbox_window_free (OHNativeWindow *window)
{
  if (window == NULL)
    return;
  free (window->pixels);
  free (window);
}

const unsigned char *
harmony_simbox_window_get_pixels (OHNativeWindow *window, int *width, int *height)
{
  if (width)
    *width = window->width;
  if (height)
    *height = window->height;
  return window->pixels;
}

int32_t
OH_NativeWindow_NativeWindowHandleOpt (OHNativeWindow *window, int code, ...)
{
  va_list args;
  int32_t rc = 0;

  if (window == NULL)
    return -1;

  va_start (args, code);
  switch (code)
    {
    case SET_BUFFER_GEOMETRY:
      {
        int width = va_arg (args, int);
        int height = va_arg (args, int);
        if (width > 0 && height > 0)
          harmony_simbox_alloc (window, width, height);
      }
      break;
    case GET_BUFFER_GEOMETRY:
      {
        int *height = va_arg (args, int *);
        int *width = va_arg (args, int *);
        if (height)
          *height = window->height;
        if (width)
          *width = window->width;
      }
      break;
    case GET_FORMAT:
      {
        int *format = va_arg (args, int *);
        if (format)
          *format = window->format;
      }
      break;
    case SET_FORMAT:
      window->format = va_arg (args, int);
      window->buffer.handle.format = window->format;
      break;
    case GET_USAGE:
      {
        uint64_t *usage = va_arg (args, uint64_t *);
        if (usage)
          *usage = window->usage;
      }
      break;
    case SET_USAGE:
      window->usage = va_arg (args, uint64_t);
      window->buffer.handle.usage = window->usage;
      break;
    default:
      rc = -1;
      break;
    }
  va_end (args);

  return rc;
}

int32_t
OH_NativeWindow_NativeWindowRequestBuffer (OHNativeWindow *window,
                                           OHNativeWindowBuffer **buffer,
                                           int *fenceFd)
{
  if (window == NULL || buffer == NULL)
    return -1;

  window->buffer.native.data = window->pixels;
  *buffer = &window->buffer;
  if (fenceFd)
    *fenceFd = -1;
  return 0;
}

int32_t
OH_NativeWindow_NativeWindowFlushBuffer (OHNativeWindow *window,
                                         OHNativeWindowBuffer *buffer,
                                         int fenceFd,
                                         Region region)
{
  return 0;
}

int32_t
OH_NativeWindow_NativeWindowAbortBuffer (OHNativeWindow *window,
                                         OHNativeWindowBuffer *buffer)
{
  return 0;
}

BufferHandle *
OH_NativeWindow_GetBufferHandleFromNative (OHNativeWindowBuffer *buffer)
{
  if (buffer == NULL)
    return NULL;
  return &buffer->handle;
}

int32_t
OH_NativeBuffer_FromNativeWindowBuffer (OHNativeWindowBuffer *windowBuffer,
                                        OH_NativeBuffer **buffer)
{
  if (windowBuffer == NULL || buffer == NULL)
    return -1;
  *buffer = &windowBuffer->native;
  return 0;
}

int32_t
OH_NativeBuffer_Map (OH_NativeBuffer *buffer, void **virAddr)
{
  if (buffer == NULL || virAddr == NULL)
    return -1;
  *virAddr = buffer->data;
  return 0;
}

int32_t
OH_NativeBuffer_Unmap (OH_NativeBuffer *buffer)
{
  return 0;
}
