gdk_harmony_sources = files([
  'gdkharmonyinit.c',
  'gdkharmonydisplay.c',
  'gdkharmonymonitor.c',
  'gdkharmonykeymap.c',
  'gdkharmonykeysyms.c',
  'gdkharmonydevice.c',
  'gdkharmonyseat.c',
  'gdkharmonysurface.c',
  'gdkharmonytoplevel.c',
  'gdkharmonypopup.c',
  'gdkharmonycairocontext.c',
  'gdkharmonyglcontext.c',
  'gdkharmonyevents.c',
  'gdkharmonyclipboard.c',
  'gdkharmonydnd.c',
])

gdk_harmony_public_headers = files([
  'gdkharmony.h',
  'gdkharmonyinit.h',
  'gdkharmonydisplay.h',
  'gdkharmonymonitor.h',
  'gdkharmonydevice.h',
  'gdkharmonyseat.h',
  'gdkharmonysurface.h',
])

install_headers(gdk_harmony_public_headers, subdir: 'gtk-4.0/gdk/harmony/')

native_window_lib = cc.find_library('native_window', dirs: [harmony_sysroot_libdir], required: true)
native_buffer_lib = cc.find_library('native_buffer', dirs: [harmony_sysroot_libdir], required: true)
hilog_lib = cc.find_library('hilog_ndk.z', dirs: [harmony_sysroot_libdir], required: false)
egl_lib = cc.find_library('EGL', dirs: [harmony_sysroot_libdir], required: true)
gles_lib = cc.find_library('GLESv3', dirs: [harmony_sysroot_libdir], required: true)

gdk_harmony_deps = [
  native_window_lib,
  native_buffer_lib,
  hilog_lib,
  egl_lib,
  gles_lib,
]

libgdk_harmony = static_library('gdk-harmony',
  sources: [ gdk_harmony_sources, gdk_gen_headers ],
  include_directories: [ confinc, gdkinc, ],
  c_args: [ libgdk_c_args, common_cflags, ],
  dependencies: [ gdk_deps, gdk_harmony_deps, ],
  gnu_symbol_visibility: symbol_visibility,
)