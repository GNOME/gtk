#!/usr/bin/env bash
# Copyright (c) 2026 The GTK Team
# SPDX-License-Identifier: LGPL-2.1-or-later
#
# Cross-compile the GTK4 runtime dependency stack for harmony
# (aarch64-linux-ohos) with the harmony SDK.
#
# The resulting prefix contains shared libraries, headers and pkg-config
# files for: zlib, libffi, pcre2, expat, libpng, freetype, pixman,
# fontconfig, gettext-runtime (libintl), glib, cairo, fribidi, harfbuzz,
# libjpeg-turbo, libtiff, libdrm, gdk-pixbuf, libepoxy, graphene and pango.
#
# Overridable environment variables:
#   HARMONY_SDK             path to the SDK "native" directory (contains
#                           llvm/ and sysroot/)
#   HARMONY_PREFIX          install prefix (default: <repo>/_harmony_build/deps)
#   HARMONY_DEPS_BUILD_DIR  per-package build directories
#   HARMONY_SRC_CACHE       downloaded/extracted source cache
#   HARMONY_JOBS            parallel make jobs (default: nproc)
#   HARMONY_GH_MIRROR       mirror prefix for GitHub URLs, e.g.
#                           https://gh-proxy.com/https://github.com
#   HARMONY_GNOME_MIRROR    GNOME source mirror prefix
#                           (default: https://download.gnome.org/sources)
#   HARMONY_FORCE_REBUILD   set to 1 to ignore completed package stamps
#
# Usage:
#   build-aux/harmony/build-deps.sh

set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
ROOT_DIR="$(cd "$SCRIPT_DIR/../.." && pwd)"

BUILD_DIR="${GTK_HARMONY_BUILD_DIR:-$ROOT_DIR/_harmony_build}"
PREFIX="${HARMONY_PREFIX:-$BUILD_DIR/deps}"
BUILD_ROOT="${HARMONY_DEPS_BUILD_DIR:-$BUILD_DIR/deps-build}"
SRC_ROOT="${HARMONY_SRC_CACHE:-$BUILD_DIR/src}"
JOBS="${HARMONY_JOBS:-$(nproc 2>/dev/null || echo 4)}"
GH_MIRROR="${HARMONY_GH_MIRROR:-}"
GNOME_MIRROR="${HARMONY_GNOME_MIRROR:-https://download.gnome.org/sources}"

log () { printf '==> %s\n' "$*"; }
die () { printf 'ERROR: %s\n' "$*" >&2; exit 1; }

# ---------------------------------------------------------------------------
# 1. Resolve the SDK and generate the Meson cross file
# ---------------------------------------------------------------------------

find_sdk () {
  local candidate
  for candidate in \
      "${HARMONY_SDK:-}" \
      "${HARMONY_NDK_HOME:-}/native" \
      "/opt/harmony-sdk/native" \
      "$HOME/harmony-sdk/native" \
      "$HOME/harmony-sdk/native"; do
    if [ -n "$candidate" ] &&
       [ -x "$candidate/llvm/bin/aarch64-unknown-linux-ohos-clang" ] &&
       [ -d "$candidate/sysroot" ]; then
      printf '%s\n' "$candidate"
      return 0
    fi
  done
  return 1
}

HARMONY_SDK="$(find_sdk)" || die "harmony SDK not found; set HARMONY_SDK to the SDK 'native' directory"
export HARMONY_SDK
export HARMONY_PREFIX="$PREFIX"
export HARMONY_JOBS="$JOBS"

CC="$HARMONY_SDK/llvm/bin/aarch64-unknown-linux-ohos-clang"
CXX="$HARMONY_SDK/llvm/bin/aarch64-unknown-linux-ohos-clang++"
AR="$HARMONY_SDK/llvm/bin/llvm-ar"
RANLIB="$HARMONY_SDK/llvm/bin/llvm-ranlib"
STRIP="$HARMONY_SDK/llvm/bin/llvm-strip"
SYSROOT="$HARMONY_SDK/sysroot"
SYSROOT_LIBDIR="$SYSROOT/usr/lib/aarch64-linux-ohos"

mkdir -p "$PREFIX/lib/pkgconfig" "$PREFIX/include" "$PREFIX/bin" "$PREFIX/share" \
         "$BUILD_ROOT" "$SRC_ROOT" "$PREFIX/.stamps"

CROSS_FILE="$BUILD_ROOT/harmony.cross"
sed -e "s#@HARMONY_SDK@#$HARMONY_SDK#g" \
    -e "s#@HARMONY_PREFIX@#$PREFIX#g" \
    "$SCRIPT_DIR/harmony-cross.txt.in" > "$CROSS_FILE"

export PKG_CONFIG_PATH="$PREFIX/lib/pkgconfig"
export PKG_CONFIG_LIBDIR="$PREFIX/lib/pkgconfig"
unset PKG_CONFIG_SYSROOT_DIR || true
export PATH="$PREFIX/bin:$PATH"

export CC CXX AR RANLIB STRIP
export CFLAGS="-O2 -fPIC -I$PREFIX/include"
export CXXFLAGS="-O2 -fPIC -I$PREFIX/include"
export LDFLAGS="-L$PREFIX/lib -Wl,-rpath-link,$PREFIX/lib"
export CMAKE_PREFIX_PATH="$PREFIX"

# Minimal pkg-config files for the platform EGL/GLES libraries shipped in the
# SDK sysroot. libepoxy and GTK look them up via pkg-config.
cat > "$PREFIX/lib/pkgconfig/egl.pc" <<EOF
prefix=$SYSROOT/usr
libdir=$SYSROOT_LIBDIR
includedir=$SYSROOT/usr/include

Name: egl
Description: EGL for harmony
Version: 1.5
Libs: -L\${libdir} -lEGL
Cflags: -I\${includedir}
EOF
cat > "$PREFIX/lib/pkgconfig/glesv2.pc" <<EOF
prefix=$SYSROOT/usr
libdir=$SYSROOT_LIBDIR
includedir=$SYSROOT/usr/include

Name: glesv2
Description: OpenGL ES 2.0 / 3.0 for harmony
Version: 3.0
Libs: -L\${libdir} -lGLESv2
Cflags: -I\${includedir}
EOF

# ---------------------------------------------------------------------------
# 2. Source fetching
# ---------------------------------------------------------------------------

fetch () {
  local name="$1"
  shift
  local target="$SRC_ROOT/$name"
  local url

  if [ -s "$target" ]; then
    return 0
  fi

  for url in "$@"; do
    log "Downloading $name"
    if curl -fL --retry 3 --retry-delay 2 -o "$target.part" "$url"; then
      mv "$target.part" "$target"
      return 0
    fi
    rm -f "$target.part"
  done
  die "Unable to download $name"
}

gh_url () {
  local path="$1"
  if [ -n "$GH_MIRROR" ]; then
    printf '%s/%s\n' "${GH_MIRROR%/}" "$path"
  fi
  printf 'https://github.com/%s\n' "$path"
}

gnome_url () {
  local path="$1"
  printf '%s/%s\n' "${GNOME_MIRROR%/}" "$path"
  if [ -n "$GH_MIRROR" ]; then
    printf '%s/GNOME/%s\n' "${GH_MIRROR%/}" "$path"
  fi
}

extract () {
  local archive="$1"
  local dir="$SRC_ROOT/${archive%.tar.*}"
  dir="${dir%.tar}"
  if [ ! -d "$dir" ]; then
    log "Extracting $archive" >&2
    tar -xf "$SRC_ROOT/$archive" -C "$SRC_ROOT"
  fi
  if [ ! -d "$dir" ]; then
    # GitHub tag archives extract to "<name>-<tag>" directories.
    local base
    base="$(basename "$dir")"
    dir="$(find "$SRC_ROOT" -maxdepth 1 -type d -name "${base%-*}-*" | head -n 1)"
  fi
  printf '%s\n' "$dir"
}

# ---------------------------------------------------------------------------
# 3. Build helpers
# ---------------------------------------------------------------------------

stamped () { [ -f "$PREFIX/.stamps/$1" ] && [ "${HARMONY_FORCE_REBUILD:-0}" != 1 ]; }
mark_done () { date -u +%Y-%m-%dT%H:%M:%SZ > "$PREFIX/.stamps/$1"; }

meson_build () {
  local pkg="$1" src="$2"
  shift 2
  if stamped "$pkg"; then
    log "Skipping $pkg (already built)"
    return 0
  fi
  local bdir="$BUILD_ROOT/$pkg"
  rm -rf "$bdir"
  log "Building $pkg (meson)"
  meson setup "$bdir" "$src" \
    --cross-file "$CROSS_FILE" \
    --prefix "$PREFIX" \
    --libdir lib \
    --default-library shared \
    --buildtype release \
    --wrap-mode nodownload \
    -Dbuild.pkg_config_path="$PREFIX/lib/pkgconfig" \
    "$@"
  # Meson emits an empty -Wl,-rpath, which the SDK lld rejects when
  # combined with linker groups ("stray --end-group").
  if [ -f "$bdir/build.ninja" ]; then
    sed -i 's/ -Wl,-rpath, / /g' "$bdir/build.ninja"
  fi
  ninja -C "$bdir" -j "$JOBS"
  meson install -C "$bdir" --no-rebuild
  mark_done "$pkg"
}

autotools_build () {
  local pkg="$1" src="$2"
  shift 2
  if stamped "$pkg"; then
    log "Skipping $pkg (already built)"
    return 0
  fi
  local bdir="$BUILD_ROOT/$pkg"
  rm -rf "$bdir"
  mkdir -p "$bdir"
  log "Building $pkg (configure)"
  (cd "$bdir" &&
   "$src/configure" --host=aarch64-linux-musl --prefix="$PREFIX" \
     --libdir="$PREFIX/lib" --enable-shared --disable-static "$@" &&
   make -j "$JOBS" &&
   make install)
  mark_done "$pkg"
}

# gperf is a build-machine tool required by fontconfig. Provide it locally
# when the host does not ship one, so the build works without root access.
ensure_host_gperf () {
  local host_tools="$BUILD_ROOT/host-tools"
  local gperf_src

  if command -v gperf >/dev/null 2>&1; then
    return 0
  fi
  if [ -x "$host_tools/bin/gperf" ]; then
    export PATH="$host_tools/bin:$PATH"
    return 0
  fi

  fetch gperf-3.1.tar.gz \
    "https://mirrors.kernel.org/gnu/gperf/gperf-3.1.tar.gz" \
    "https://ftpmirror.gnu.org/gperf/gperf-3.1.tar.gz"
  log "Building host gperf"
  rm -rf "$BUILD_ROOT/gperf-3.1"
  tar -xf "$SRC_ROOT/gperf-3.1.tar.gz" -C "$BUILD_ROOT"
  (cd "$BUILD_ROOT/gperf-3.1" &&
   ./configure --prefix="$host_tools" &&
   make -j "$JOBS" &&
   make install)
  export PATH="$host_tools/bin:$PATH"
}

# sassc (with libsass) is a build-machine tool required by the GTK theme
# build. Provide it locally when the host does not ship one.
ensure_host_sassc () {
  local host_tools="$BUILD_ROOT/host-tools"
  local libsass_src sassc_src

  if command -v sassc >/dev/null 2>&1; then
    return 0
  fi
  if [ -x "$host_tools/bin/sassc" ]; then
    export PATH="$host_tools/bin:$PATH"
    return 0
  fi

  fetch libsass-3.6.6.tar.gz \
    "https://github.com/sass/libsass/archive/refs/tags/3.6.6.tar.gz"
  fetch sassc-3.6.2.tar.gz \
    "https://github.com/sass/sassc/archive/refs/tags/3.6.2.tar.gz"
  log "Building host sassc"
  libsass_src="$(extract libsass-3.6.6.tar.gz)"
  sassc_src="$(extract sassc-3.6.2.tar.gz)"
  (cd "$libsass_src" && make -j "$JOBS" BUILDTYPE=Release)
  (cd "$sassc_src" &&
   SASS_LIBSASS_PATH="$libsass_src" make -j "$JOBS" BUILDTYPE=Release)
  mkdir -p "$host_tools/bin"
  cp "$sassc_src/bin/sassc" "$host_tools/bin/sassc"
  export PATH="$host_tools/bin:$PATH"
}

ensure_host_gperf
ensure_host_sassc

# ---------------------------------------------------------------------------
# 4. Dependency stack
# ---------------------------------------------------------------------------

SRC_ZLIB=zlib-1.3.1
fetch "$SRC_ZLIB.tar.gz" \
  "$(gh_url madler/zlib/releases/download/v1.3.1/zlib-1.3.1.tar.gz)"

SRC_FFI=libffi-3.4.7
fetch "$SRC_FFI.tar.gz" \
  "$(gh_url libffi/libffi/releases/download/v3.4.7/libffi-3.4.7.tar.gz)"

SRC_PCRE2=pcre2-10.45
fetch "$SRC_PCRE2.tar.gz" \
  "$(gh_url PCRE2Project/pcre2/releases/download/pcre2-10.45/pcre2-10.45.tar.gz)"

SRC_EXPAT=expat-2.7.1
fetch "$SRC_EXPAT.tar.xz" \
  "$(gh_url libexpat/libexpat/releases/download/R_2_7_1/expat-2.7.1.tar.xz)"

SRC_LIBPNG=libpng-1.6.47
fetch "$SRC_LIBPNG.tar.xz" \
  "https://downloads.sourceforge.net/project/libpng/libpng16/1.6.47/libpng-1.6.47.tar.xz"

SRC_FREETYPE=freetype-2.13.3
fetch "$SRC_FREETYPE.tar.xz" \
  "https://download.savannah.gnu.org/releases/freetype/freetype-2.13.3.tar.xz"

SRC_PIXMAN=pixman-0.46.4
fetch "$SRC_PIXMAN.tar.gz" \
  "https://cairographics.org/releases/pixman-0.46.4.tar.gz"

SRC_FONTCONFIG=fontconfig-2.17.0
fetch "$SRC_FONTCONFIG.tar.gz" \
  "https://gitlab.freedesktop.org/fontconfig/fontconfig/-/archive/2.17.0/fontconfig-2.17.0.tar.gz"

SRC_GETTEXT=gettext-0.24
fetch "$SRC_GETTEXT.tar.xz" \
  "https://mirrors.aliyun.com/gnu/gettext/gettext-0.24.tar.xz" \
  "https://mirrors.kernel.org/gnu/gettext/gettext-0.24.tar.xz" \
  "https://ftpmirror.gnu.org/gettext/gettext-0.24.tar.xz"

SRC_GLIB=glib-2.90.3
fetch "$SRC_GLIB.tar.xz" \
  "$(gnome_url glib/2.90/glib-2.90.3.tar.xz)"

SRC_CAIRO=cairo-1.18.4
fetch "$SRC_CAIRO.tar.xz" \
  "https://cairographics.org/releases/cairo-1.18.4.tar.xz"

SRC_FRIBIDI=fribidi-1.0.16
fetch "$SRC_FRIBIDI.tar.xz" \
  "$(gh_url fribidi/fribidi/releases/download/v1.0.16/fribidi-1.0.16.tar.xz)"

SRC_HARFBUZZ=harfbuzz-11.2.1
fetch "$SRC_HARFBUZZ.tar.xz" \
  "$(gh_url harfbuzz/harfbuzz/releases/download/11.2.1/harfbuzz-11.2.1.tar.xz)"

SRC_LIBDRM=libdrm-2.4.124
fetch "$SRC_LIBDRM.tar.xz" \
  "https://dri.freedesktop.org/libdrm/libdrm-2.4.124.tar.xz"

SRC_LIBTIFF=libtiff-4.7.0
fetch "$SRC_LIBTIFF.tar.gz" \
  "https://gitlab.com/libtiff/libtiff/-/archive/v4.7.0/libtiff-v4.7.0.tar.gz"

SRC_JPEG=libjpeg-turbo-3.1.0
fetch "$SRC_JPEG.tar.gz" \
  "$(gh_url libjpeg-turbo/libjpeg-turbo/releases/download/3.1.0/libjpeg-turbo-3.1.0.tar.gz)"

SRC_GDKPIXBUF=gdk-pixbuf-2.44.3
fetch "$SRC_GDKPIXBUF.tar.xz" \
  "$(gnome_url gdk-pixbuf/2.44/gdk-pixbuf-2.44.3.tar.xz)"

SRC_EPOXY=libepoxy-1.5.10
fetch "$SRC_EPOXY.tar.gz" \
  "$(gh_url anholt/libepoxy/archive/refs/tags/1.5.10.tar.gz)"

SRC_GRAPHENE=graphene-1.10.8
fetch "$SRC_GRAPHENE.tar.xz" \
  "$(gnome_url graphene/1.10/graphene-1.10.8.tar.xz)"

SRC_PANGO=pango-1.59.0
fetch "$SRC_PANGO.tar.xz" \
  "$(gnome_url pango/1.59/pango-1.59.0.tar.xz)"

# --- zlib ------------------------------------------------------------------
if ! stamped zlib; then
  dir="$(extract "$SRC_ZLIB.tar.gz")"
  bdir="$BUILD_ROOT/zlib"; rm -rf "$bdir"; mkdir -p "$bdir"
  log "Building zlib"
  (cd "$bdir" && CHOST=aarch64-linux-ohos "$dir/configure" \
      --prefix="$PREFIX" --shared &&
   make -j "$JOBS" && make install)
  mark_done zlib
fi

# --- libffi ----------------------------------------------------------------
dir="$(extract "$SRC_FFI.tar.gz")"
autotools_build libffi "$dir" --disable-docs

# --- pcre2 -----------------------------------------------------------------
dir="$(extract "$SRC_PCRE2.tar.gz")"
autotools_build pcre2 "$dir" --enable-unicode --disable-pcre2grep --disable-pcre2test

# --- expat -----------------------------------------------------------------
dir="$(extract "$SRC_EXPAT.tar.xz")"
autotools_build expat "$dir" --without-docbook --without-xmlwf --without-examples

# --- libpng ----------------------------------------------------------------
dir="$(extract "$SRC_LIBPNG.tar.xz")"
autotools_build libpng "$dir"

# --- freetype --------------------------------------------------------------
dir="$(extract "$SRC_FREETYPE.tar.xz")"
meson_build freetype "$dir" \
  -Dtests=disabled \
  -Dbrotli=disabled -Dbzip2=disabled -Dpng=enabled -Dzlib=enabled \
  -Dharfbuzz=disabled

# --- pixman ----------------------------------------------------------------
dir="$(extract "$SRC_PIXMAN.tar.gz")"
meson_build pixman "$dir" \
  -Dtests=disabled -Ddemos=disabled -Dopenmp=disabled -Dgtk=disabled

# --- fontconfig ------------------------------------------------------------
dir="$(extract "$SRC_FONTCONFIG.tar.gz")"
meson_build fontconfig "$dir" \
  -Ddoc=disabled -Ddoc-txt=disabled -Ddoc-man=disabled -Ddoc-pdf=disabled \
  -Ddoc-html=disabled -Dnls=disabled -Dtests=disabled -Dtools=disabled \
  -Dcache-build=disabled -Dxml-backend=expat

# --- gettext-runtime (libintl) ---------------------------------------------
if ! stamped gettext-runtime; then
  dir="$(extract "$SRC_GETTEXT.tar.xz")"
  if [ -f "$dir/gettext-runtime/config.status" ] || [ -f "$dir/config.status" ]; then
    # gettext's configure refuses to run out of tree when the source tree
    # has already been configured; refresh the extracted tree.
    rm -rf "$dir"
    tar -xf "$SRC_ROOT/$SRC_GETTEXT.tar.xz" -C "$SRC_ROOT"
  fi
  bdir="$BUILD_ROOT/gettext-runtime"; rm -rf "$bdir"; mkdir -p "$bdir"
  log "Building gettext-runtime (configure)"
  (cd "$bdir" &&
   "$dir/gettext-runtime/configure" --host=aarch64-linux-musl \
     --prefix="$PREFIX" --libdir="$PREFIX/lib" --enable-shared \
     --disable-static --disable-c++ --disable-java --disable-csharp &&
   make -j "$JOBS" &&
   make install)
  cat > "$PREFIX/lib/pkgconfig/intl.pc" <<EOF
prefix=$PREFIX
exec_prefix=\${prefix}
libdir=\${exec_prefix}/lib
includedir=\${prefix}/include

Name: intl
Description: GNU gettext internationalization library
Version: 0.24
Libs: -L\${libdir} -lintl
Cflags: -I\${includedir}
EOF
  mark_done gettext-runtime
fi

# --- glib ------------------------------------------------------------------
dir="$(extract "$SRC_GLIB.tar.xz")"
meson_build glib "$dir" \
  -Dtests=false -Dinstalled_tests=false \
  -Dintrospection=disabled -Ddocumentation=false -Dman-pages=disabled \
  -Dnls=disabled -Dsysprof=disabled -Dselinux=disabled -Dlibmount=disabled \
  -Dxattr=false -Dglib_debug=disabled

# --- cairo -----------------------------------------------------------------
dir="$(extract "$SRC_CAIRO.tar.xz")"
meson_build cairo "$dir" \
  -Dtests=disabled -Dspectre=disabled -Dsymbol-lookup=disabled \
  -Dxlib=disabled -Dxcb=disabled -Dquartz=disabled -Ddwrite=disabled \
  -Dtee=disabled -Dgtk_doc=false \
  -Dfreetype=enabled -Dfontconfig=enabled -Dpng=enabled -Dzlib=enabled \
  -Dglib=enabled

# --- fribidi ---------------------------------------------------------------
dir="$(extract "$SRC_FRIBIDI.tar.xz")"
meson_build fribidi "$dir" \
  -Ddocs=false -Dtests=false

# --- harfbuzz --------------------------------------------------------------
dir="$(extract "$SRC_HARFBUZZ.tar.xz")"
meson_build harfbuzz "$dir" \
  -Dtests=disabled -Ddocs=disabled -Dintrospection=disabled \
  -Dutilities=disabled -Dicu=disabled -Dgraphite2=disabled \
  -Dfreetype=enabled -Dglib=enabled -Dcairo=enabled -Dgobject=enabled

# --- cmake-based packages --------------------------------------------------
cat > "$BUILD_ROOT/harmony-cmake-toolchain.cmake" <<EOF
set(CMAKE_SYSTEM_NAME Linux)
set(CMAKE_SYSTEM_PROCESSOR aarch64)
set(CMAKE_C_COMPILER "$CC")
set(CMAKE_CXX_COMPILER "$CXX")
set(CMAKE_AR "$AR")
set(CMAKE_RANLIB "$RANLIB")
set(CMAKE_PREFIX_PATH "$PREFIX")
set(CMAKE_FIND_ROOT_PATH "$PREFIX" "$SYSROOT")
set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)
set(CMAKE_FIND_ROOT_PATH_MODE_LIBRARY ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_INCLUDE ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_PACKAGE ONLY)
set(CMAKE_C_FLAGS "-O2 -fPIC")
set(CMAKE_SHARED_LINKER_FLAGS "-L$PREFIX/lib")
EOF

if ! stamped libjpeg-turbo; then
  dir="$(extract "$SRC_JPEG.tar.gz")"
  bdir="$BUILD_ROOT/libjpeg-turbo"; rm -rf "$bdir"
  log "Building libjpeg-turbo (cmake)"
  cmake -S "$dir" -B "$bdir" \
    -DCMAKE_TOOLCHAIN_FILE="$BUILD_ROOT/harmony-cmake-toolchain.cmake" \
    -DCMAKE_INSTALL_PREFIX="$PREFIX" \
    -DENABLE_SHARED=ON -DENABLE_STATIC=OFF -DWITH_TURBOJPEG=OFF \
    -DWITH_SIMD=ON -DWITH_TOOLS=OFF -DWITH_TESTS=OFF
  cmake --build "$bdir" -j "$JOBS"
  cmake --install "$bdir"
  mark_done libjpeg-turbo
fi

# --- libtiff ---------------------------------------------------------------
if ! stamped libtiff; then
  dir="$(extract "$SRC_LIBTIFF.tar.gz")"
  bdir="$BUILD_ROOT/libtiff"; rm -rf "$bdir"
  log "Building libtiff (cmake)"
  cmake -S "$dir" -B "$bdir" \
    -DCMAKE_TOOLCHAIN_FILE="$BUILD_ROOT/harmony-cmake-toolchain.cmake" \
    -DCMAKE_INSTALL_PREFIX="$PREFIX" \
    -DBUILD_SHARED_LIBS=ON -Dtiff-tools=OFF -Dtiff-tests=OFF \
    -Dtiff-docs=OFF -Dtiff-contrib=OFF -Dcxx=OFF \
    -Dwebp=OFF -Dzstd=OFF -Dlzma=OFF -Dlerc=OFF -Djbig=OFF \
    -Djpeg=OFF -Dlibdeflate=OFF -Dld-version-script=OFF
  cmake --build "$bdir" -j "$JOBS"
  cmake --install "$bdir"
  mark_done libtiff
fi

# --- libdrm (drm_fourcc.h for GTK) -----------------------------------------
dir="$(extract "$SRC_LIBDRM.tar.xz")"
meson_build libdrm "$dir" \
  -Dintel=disabled -Dradeon=disabled -Damdgpu=disabled -Dnouveau=disabled \
  -Dvmwgfx=disabled -Dfreedreno=disabled -Dvc4=disabled -Detnaviv=disabled \
  -Dcairo-tests=disabled -Dman-pages=disabled -Dvalgrind=disabled \
  -Dtests=false -Dudev=false

# --- gdk-pixbuf ------------------------------------------------------------
dir="$(extract "$SRC_GDKPIXBUF.tar.xz")"
meson_build gdk-pixbuf "$dir" \
  -Dpng=enabled -Djpeg=enabled -Dtiff=disabled -Dgif=disabled \
  -Dglycin=disabled -Dothers=disabled -Dintrospection=disabled \
  -Dtests=false -Dinstalled_tests=false -Dman=false -Ddocumentation=false \
  -Dgio_sniffing=false -Dthumbnailer=disabled -Drelocatable=false

# --- libepoxy --------------------------------------------------------------
dir="$(extract "$SRC_EPOXY.tar.gz")"
meson_build libepoxy "$dir" \
  -Dglx=no -Degl=yes -Dx11=false -Dtests=false -Ddocs=false

# --- graphene --------------------------------------------------------------
dir="$(extract "$SRC_GRAPHENE.tar.xz")"
meson_build graphene "$dir" \
  -Dtests=false -Dinstalled_tests=false -Dintrospection=disabled \
  -Dgobject_types=true

# --- pango -----------------------------------------------------------------
dir="$(extract "$SRC_PANGO.tar.xz")"
meson_build pango "$dir" \
  -Ddocumentation=false -Dgtk_doc=false -Dman-pages=false \
  -Dintrospection=disabled -Dbuild-testsuite=false -Dbuild-examples=false \
  -Dfontconfig=enabled -Dfreetype=enabled -Dcairo=enabled \
  -Dlibthai=disabled -Dxft=disabled -Dsysprof=disabled

log "Dependency stack installed into $PREFIX"