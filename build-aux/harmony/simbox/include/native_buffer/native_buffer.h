/*
 * Host-side simulation of the native buffer API for the harmony backend.
 * Used only by the simbox verification harness; not installed.
 */
#pragma once

#include <stdint.h>
#include "../native_window/external_window.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef enum
{
  NATIVEBUFFER_PIXEL_FMT_RGBA_8888 = 12,
  NATIVEBUFFER_PIXEL_FMT_BGRA_8888 = 20
} OH_NativeBuffer_Format;

typedef enum
{
  NATIVEBUFFER_USAGE_CPU_READ = 1 << 0,
  NATIVEBUFFER_USAGE_CPU_WRITE = 1 << 1,
  NATIVEBUFFER_USAGE_MEM_DMA = 1 << 2
} OH_NativeBuffer_Usage;

int32_t OH_NativeBuffer_FromNativeWindowBuffer (OHNativeWindowBuffer *windowBuffer,
                                                OH_NativeBuffer **buffer);
int32_t OH_NativeBuffer_Map (OH_NativeBuffer *buffer, void **virAddr);
int32_t OH_NativeBuffer_Unmap (OH_NativeBuffer *buffer);

#ifdef __cplusplus
}
#endif
