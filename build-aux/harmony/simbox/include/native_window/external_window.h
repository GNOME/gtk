/*
 * Host-side simulation of the native window API for the harmony backend.
 * Used only by the simbox verification harness; not installed.
 */
#pragma once

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct OHNativeWindow OHNativeWindow;
typedef struct OHNativeWindowBuffer OHNativeWindowBuffer;
typedef struct OH_NativeBuffer OH_NativeBuffer;

typedef struct BufferHandle
{
  int32_t fd;
  int32_t width;
  int32_t stride;
  int32_t height;
  int32_t size;
  int32_t format;
  uint64_t usage;
  void *virAddr;
  int32_t key;
  uint64_t phyAddr;
  uint32_t reserveFds;
  uint32_t reserveInts;
} BufferHandle;

typedef struct Region
{
  struct Rect
  {
    int32_t x;
    int32_t y;
    uint32_t w;
    uint32_t h;
  } *rects;
  int32_t rectNumber;
} Region;

enum
{
  SET_BUFFER_GEOMETRY,
  GET_BUFFER_GEOMETRY,
  GET_FORMAT,
  SET_FORMAT,
  GET_USAGE,
  SET_USAGE
};

int32_t OH_NativeWindow_NativeWindowHandleOpt (OHNativeWindow *window, int code, ...);
int32_t OH_NativeWindow_NativeWindowRequestBuffer (OHNativeWindow *window,
                                                   OHNativeWindowBuffer **buffer,
                                                   int *fenceFd);
int32_t OH_NativeWindow_NativeWindowFlushBuffer (OHNativeWindow *window,
                                                 OHNativeWindowBuffer *buffer,
                                                 int fenceFd,
                                                 Region region);
int32_t OH_NativeWindow_NativeWindowAbortBuffer (OHNativeWindow *window,
                                                 OHNativeWindowBuffer *buffer);
BufferHandle *OH_NativeWindow_GetBufferHandleFromNative (OHNativeWindowBuffer *buffer);

OHNativeWindow *harmony_simbox_window_new (int width, int height);
void harmony_simbox_window_free (OHNativeWindow *window);
const unsigned char *harmony_simbox_window_get_pixels (OHNativeWindow *window,
                                                       int *width,
                                                       int *height);

#ifdef __cplusplus
}
#endif
