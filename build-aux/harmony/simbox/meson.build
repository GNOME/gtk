# Host-side simulation harness for the harmony GDK backend.
# Built only when -Dharmony-simbox=true.

simbox_inc = include_directories('include')

simbox_native_window_lib = shared_library('native_window',
  sources: ['harmony-simbox-window.c'],
  include_directories: [simbox_inc],
  c_args: common_cflags,
  gnu_symbol_visibility: 'default',
  install: false,
)

simbox_native_buffer_lib = shared_library('native_buffer',
  sources: ['harmony-simbox-window.c'],
  include_directories: [simbox_inc],
  c_args: common_cflags,
  gnu_symbol_visibility: 'default',
  install: false,
)

# libc helpers required by the harmony compiler's fortified libc ABI but
# absent from the general-purpose musl runtime used by the emulator.
simbox_compat_lib = shared_library('harmony-simbox-compat',
  sources: ['harmony-simbox-compat.c'],
  c_args: common_cflags,
  gnu_symbol_visibility: 'default',
  install: false,
)

# Replace the link-time EGL/GLES stubs with a clean failure implementation.
simbox_egl_lib = shared_library('EGL',
  sources: ['harmony-simbox-egl.c'],
  c_args: common_cflags,
  gnu_symbol_visibility: 'default',
  install: false,
)

harmony_simbox = executable('harmony-simbox',
  sources: ['harmony-simbox-main.c'],
  include_directories: [confinc, simbox_inc, include_directories('../../..')],
  c_args: common_cflags,
  dependencies: [libgtk_dep, cairo_dep],
  link_with: [gtk4_demo_lib, simbox_native_window_lib],
  install: false,
)
