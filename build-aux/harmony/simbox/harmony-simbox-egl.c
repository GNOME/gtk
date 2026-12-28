/*
 * Copyright (c) 2026 The GTK Team
 * SPDX-License-Identifier: LGPL-2.1-or-later
 *
 * Minimal EGL/GLES shims for the simbox harness. The simulated environment
 * has no GPU, so EGL initialization fails cleanly and GSK falls back to the
 * cairo renderer instead of calling into the link-time stub libraries.
 */
#include <stdint.h>

typedef void *EGLDisplay;
typedef void *EGLConfig;
typedef void *EGLContext;
typedef void *EGLSurface;
typedef void *EGLSync;
typedef unsigned int EGLBoolean;
typedef unsigned int EGLenum;
typedef int32_t EGLint;
typedef int32_t EGLAttrib;

EGLDisplay eglGetDisplay (void *native_display) { return (EGLDisplay) 0; }
EGLBoolean eglInitialize (EGLDisplay dpy, EGLint *major, EGLint *minor) { return 0; }
EGLBoolean eglTerminate (EGLDisplay dpy) { return 1; }
EGLBoolean eglChooseConfig (EGLDisplay dpy, const EGLint *attribs, EGLConfig *configs,
                            EGLint config_size, EGLint *num_config) { return 0; }
EGLBoolean eglBindAPI (EGLenum api) { return 0; }
EGLContext eglCreateContext (EGLDisplay dpy, EGLConfig config, EGLContext share,
                             const EGLint *attribs) { return (EGLContext) 0; }
EGLBoolean eglDestroyContext (EGLDisplay dpy, EGLContext ctx) { return 1; }
EGLBoolean eglMakeCurrent (EGLDisplay dpy, EGLSurface draw, EGLSurface read,
                           EGLContext ctx) { return 0; }
EGLContext eglGetCurrentContext (void) { return (EGLContext) 0; }
EGLSurface eglCreatePbufferSurface (EGLDisplay dpy, EGLConfig config,
                                    const EGLint *attribs) { return (EGLSurface) 0; }
EGLBoolean eglDestroySurface (EGLDisplay dpy, EGLSurface surface) { return 1; }
EGLBoolean eglSwapBuffers (EGLDisplay dpy, EGLSurface surface) { return 0; }
EGLint eglGetError (void) { return 0x300D; }
EGLBoolean eglGetConfigAttrib (EGLDisplay dpy, EGLConfig config, EGLint attribute,
                               EGLint *value) { return 0; }
EGLDisplay eglGetPlatformDisplay (EGLenum platform, void *native_display,
                                  const EGLAttrib *attrib_list) { return (EGLDisplay) 0; }
EGLDisplay eglGetPlatformDisplayEXT (EGLenum platform, void *native_display,
                                     const EGLint *attrib_list) { return (EGLDisplay) 0; }

void glPixelStorei (unsigned int pname, int param) {}
void glReadPixels (int x, int y, int width, int height, unsigned int format,
                   unsigned int type, void *pixels) {}
