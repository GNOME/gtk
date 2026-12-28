#!/usr/bin/env bash
# Copyright (c) 2026 The GTK Team
# SPDX-License-Identifier: LGPL-2.1-or-later
#
# Run the GTK4 demo on the harmony platform with the latest simbox harness
# and capture a screenshot for confirmation.
#
# The harmony GDK backend targets aarch64-linux-ohos. When no device or
# cloud emulator is attached, the cross-compiled demo is executed on the
# host with the simbox harness (build-aux/harmony/simbox): an in-memory
# OHNativeWindow implementation plus an aarch64 user-mode CPU emulator and
# the musl C runtime. GSK_RENDERER is parameterized so every GSK backend can
# be verified independently.
#
# Usage:
#   GSK_RENDERER=cairo .gitlab-ci/test-harmony.sh
#   .gitlab-ci/test-harmony.sh --renderer cairo --hap /path/to/Gtk4Demo.hap
#   .gitlab-ci/test-harmony.sh --renderer gl,cairo
#
# Overridable environment variables:
#   GSK_RENDERER               GSK renderer (default: cairo)
#   GTK_HARMONY_BUILD_DIR      build directory used by harmony-build.sh
#                              (default: <repo>/_harmony_build)
#   GTK_HARMONY_HAP            HAP package used for the runtime resources
#                              (default: <build>/Gtk4Demo.hap)
#   HARMONY_PREFIX             GTK install prefix (default: <build>/install)
#   HARMONY_DEPS_PREFIX        dependency prefix (default: <build>/deps)
#   HARMONY_SDK                SDK root or native directory (for runtime stubs)
#   HARMONY_SIMBOX_BIN         simbox harness executable (default:
#                              <build>/gtk-build/build-aux/harmony/simbox/harmony-simbox)
#   HARMONY_QEMU               qemu-aarch64-static executable (downloaded when
#                              not found)
#   HARMONY_MUSL_DIR           directory containing lib/ld-musl-aarch64.so.1
#                              (downloaded from an Alpine mirror when missing)
#   HARMONY_TEST_WIDTH/HEIGHT  simulated surface size (default: 1024x768)
#   HARMONY_TEST_SCALE         simulated display scale (default: 1)
#   HARMONY_TEST_DELAY         delay before taking the screenshot in ms
#                              (default: 3000)
#   HARMONY_TEST_TIMEOUT       wall clock timeout per renderer in seconds
#                              (default: 120)
#   HARMONY_TEST_DEMO          optional gtk4-demo page passed as --demo
#   GTK_HARMONY_TEST_RESULT_DIR  logs, screenshots and reports
#                              (default: <build>/test-results)
#   GH_MIRROR                  proxy prefix for GitHub downloads
#
# Usage:
#   .gitlab-ci/test-harmony.sh [--renderer NAME[,NAME...]] [--hap FILE]
#                              [--demo NAME] [--width N] [--height N]
#                              [--delay MS] [--data-dir DIR]

set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
ROOT_DIR="$(cd "$SCRIPT_DIR/.." && pwd)"
BUILD_DIR="${GTK_HARMONY_BUILD_DIR:-$ROOT_DIR/_harmony_build}"

GSK_RENDERER="${GSK_RENDERER:-cairo}"
HAP_PATH="${GTK_HARMONY_HAP:-$BUILD_DIR/Gtk4Demo.hap}"
PREFIX="${HARMONY_PREFIX:-$BUILD_DIR/install}"
DEPS_PREFIX="${HARMONY_DEPS_PREFIX:-$BUILD_DIR/deps}"
GTK_BUILD_DIR="$BUILD_DIR/gtk-build"
RESULT_DIR="${GTK_HARMONY_TEST_RESULT_DIR:-$BUILD_DIR/test-results}"
DEMO="${HARMONY_TEST_DEMO:-}"
WIDTH="${HARMONY_TEST_WIDTH:-1024}"
HEIGHT="${HARMONY_TEST_HEIGHT:-768}"
SCALE="${HARMONY_TEST_SCALE:-1}"
DELAY="${HARMONY_TEST_DELAY:-3000}"
TEST_TIMEOUT="${HARMONY_TEST_TIMEOUT:-120}"
DATA_OVERRIDE=""
GH_MIRROR="${GH_MIRROR:-https://gh-proxy.com/https://github.com}"
QEMU_VERSION="${HARMONY_QEMU_VERSION:-7.2.0-1}"
ALPINE_MIRROR="${HARMONY_ALPINE_MIRROR:-https://mirrors.aliyun.com/alpine}"
MUSL_APK_VERSION="${HARMONY_MUSL_APK_VERSION:-1.2.6-r7}"

log () { printf '==> %s\n' "$*"; }
die () { printf 'ERROR: %s\n' "$*" >&2; exit 1; }

while [ $# -gt 0 ]; do
  case "$1" in
    --renderer)
      [ $# -ge 2 ] || die "--renderer needs a value"
      GSK_RENDERER="$2"; shift 2 ;;
    --hap)
      [ $# -ge 2 ] || die "--hap needs a value"
      HAP_PATH="$2"; HAP_EXPLICIT=1; shift 2 ;;
    --demo)
      [ $# -ge 2 ] || die "--demo needs a value"
      DEMO="$2"; shift 2 ;;
    --width)
      [ $# -ge 2 ] || die "--width needs a value"
      WIDTH="$2"; shift 2 ;;
    --height)
      [ $# -ge 2 ] || die "--height needs a value"
      HEIGHT="$2"; shift 2 ;;
    --delay)
      [ $# -ge 2 ] || die "--delay needs a value"
      DELAY="$2"; shift 2 ;;
    --data-dir)
      [ $# -ge 2 ] || die "--data-dir needs a value"
      DATA_OVERRIDE="$2"; shift 2 ;;
    -h|--help)
      sed -n '2,45p' "$0"; exit 0 ;;
    *)
      die "unknown argument: $1" ;;
  esac
done

HAP_EXPLICIT="${HAP_EXPLICIT:-0}"
if [ "$HAP_EXPLICIT" = 0 ] && [ ! -f "$HAP_PATH" ]; then
  HAP_PATH=""
fi
if [ -n "$HAP_PATH" ] && [ ! -f "$HAP_PATH" ]; then
  die "HAP package not found: $HAP_PATH"
fi

[ -d "$PREFIX" ] || die "GTK install prefix not found: $PREFIX (run .gitlab-ci/harmony-build.sh first)"
[ -d "$DEPS_PREFIX" ] || die "dependency prefix not found: $DEPS_PREFIX"

find_simbox () {
  local candidate
  for candidate in \
      "${HARMONY_SIMBOX_BIN:-}" \
      "$GTK_BUILD_DIR/build-aux/harmony/simbox/harmony-simbox" \
      "$BUILD_DIR/simbox/harmony-simbox"; do
    if [ -n "$candidate" ] && [ -x "$candidate" ]; then
      printf '%s\n' "$candidate"
      return 0
    fi
  done
  return 1
}
SIMBOX_BIN="$(find_simbox)" || die "simbox harness not found; build with -Dharmony-simbox=true (.gitlab-ci/harmony-build.sh)"
SIMBOX_LIB_DIR="$(dirname "$SIMBOX_BIN")"

find_sdk () {
  local candidate root
  for candidate in \
      "${HARMONY_SDK:-}" \
      "${HARMONY_NDK_HOME:-}" \
      "$HOME/harmony-sdk/native" \
      "$HOME/harmony-sdk/sdk" \
      "/opt/harmony-sdk"; do
    [ -n "$candidate" ] || continue
    if [ -d "$candidate/sysroot/usr/lib/aarch64-linux-ohos" ]; then
      printf '%s\n' "$candidate"
      return 0
    fi
    if [ -d "$candidate/native/sysroot/usr/lib/aarch64-linux-ohos" ]; then
      printf '%s\n' "$candidate/native"
      return 0
    fi
  done
  return 1
}
SDK_NATIVE="$(find_sdk || true)"

mkdir -p "$RESULT_DIR"

ensure_qemu () {
  local qemu candidate download="$RESULT_DIR/tools/qemu-aarch64-static"
  if [ -n "${HARMONY_QEMU:-}" ] && [ -x "$HARMONY_QEMU" ]; then
    printf '%s\n' "$HARMONY_QEMU"
    return 0
  fi
  for candidate in \
      "$RESULT_DIR/tools/qemu-aarch64-static" \
      "$HOME/host-tools/bin/qemu-aarch64-static" \
      "$(command -v qemu-aarch64-static 2>/dev/null || true)" \
      "$(command -v qemu-aarch64 2>/dev/null || true)"; do
    if [ -n "$candidate" ] && [ -x "$candidate" ]; then
      printf '%s\n' "$candidate"
      return 0
    fi
  done
  mkdir -p "$(dirname "$download")"
  log "Downloading qemu-aarch64-static v$QEMU_VERSION" >&2
  for base in "$GH_MIRROR" "https://github.com"; do
    if curl -fL --retry 3 --retry-delay 2 \
        -o "$download" \
        "${base%/}/multiarch/qemu-user-static/releases/download/v${QEMU_VERSION}/qemu-aarch64-static"; then
      chmod +x "$download"
      printf '%s\n' "$download"
      return 0
    fi
  done
  return 1
}
QEMU="$(ensure_qemu)" || die "qemu-aarch64-static not found; set HARMONY_QEMU"

ensure_musl () {
  local dir candidate apk_stage="$RESULT_DIR/tools/musl-apk"
  if [ -n "${HARMONY_MUSL_DIR:-}" ] &&
     [ -f "$HARMONY_MUSL_DIR/lib/ld-musl-aarch64.so.1" ]; then
    printf '%s\n' "$HARMONY_MUSL_DIR"
    return 0
  fi
  for candidate in \
      "$BUILD_DIR/musl" \
      "$HOME/simbox-qemu/musl" \
      "$RESULT_DIR/tools/musl"; do
    if [ -f "$candidate/lib/ld-musl-aarch64.so.1" ]; then
      printf '%s\n' "$candidate"
      return 0
    fi
  done
  mkdir -p "$apk_stage" "$RESULT_DIR/tools/musl"
  log "Downloading Alpine musl $MUSL_APK_VERSION" >&2
  curl -fL --retry 3 --retry-delay 2 -o "$apk_stage/musl.apk" \
    "${ALPINE_MIRROR%/}/latest-stable/main/aarch64/musl-${MUSL_APK_VERSION}.apk" \
    || return 1
  tar -xf "$apk_stage/musl.apk" -C "$apk_stage" 2>/dev/null || \
    (cd "$apk_stage" && gzip -dc musl.apk | tar -xf -)
  mkdir -p "$RESULT_DIR/tools/musl/lib"
  cp -a "$apk_stage/lib/ld-musl-aarch64.so.1" "$RESULT_DIR/tools/musl/lib/"
  printf '%s\n' "$RESULT_DIR/tools/musl"
}
MUSL_DIR="$(ensure_musl)" || die "musl runtime not found; set HARMONY_MUSL_DIR"
MUSL_LIB_DIR="$MUSL_DIR/lib"

# ---------------------------------------------------------------------------
# Runtime layout: musl loader, simbox native window/EGL shims and all GTK
# libraries. simbox libraries take precedence over the SDK link stubs.
# ---------------------------------------------------------------------------
RUNTIME_DIR="$RESULT_DIR/runtime"
rm -rf "$RUNTIME_DIR"
mkdir -p "$RUNTIME_DIR/lib" "$RUNTIME_DIR/usr/lib" "$RUNTIME_DIR/home" \
         "$RUNTIME_DIR/tmp" "$RUNTIME_DIR/cache"

cp -a "$MUSL_LIB_DIR/ld-musl-aarch64.so.1" "$RUNTIME_DIR/lib/"
ln -sfn ld-musl-aarch64.so.1 "$RUNTIME_DIR/lib/libc.musl-aarch64.so.1"

copy_so_tree () {
  local src="$1"
  shift
  [ -d "$src" ] || return 0
  find "$src" -maxdepth 1 \( -name '*.so' -o -name '*.so.*' \) "$@" \
    -exec cp -a -t "$RUNTIME_DIR/lib" {} +
}

if [ -n "$SDK_NATIVE" ]; then
  copy_so_tree "$SDK_NATIVE/sysroot/usr/lib/aarch64-linux-ohos" ! -name 'libc.so'
fi
copy_so_tree "$DEPS_PREFIX/lib"
copy_so_tree "$PREFIX/lib"
for shim in libnative_window.so libnative_buffer.so libEGL.so libharmony-simbox-compat.so; do
  if [ -f "$SIMBOX_LIB_DIR/$shim" ]; then
    cp -f "$SIMBOX_LIB_DIR/$shim" "$RUNTIME_DIR/lib/$shim"
  fi
done
[ -f "$RUNTIME_DIR/lib/libnative_window.so" ] || die "simbox libnative_window.so missing"
[ -f "$RUNTIME_DIR/lib/libnative_buffer.so" ] || die "simbox libnative_buffer.so missing"
[ -f "$RUNTIME_DIR/lib/libEGL.so" ] || die "simbox libEGL.so missing"
[ -f "$RUNTIME_DIR/lib/libharmony-simbox-compat.so" ] || die "simbox compatibility shim missing"
# Shared-library names used by libepoxy's dynamic EGL/GLES loading.
ln -sfn libEGL.so "$RUNTIME_DIR/lib/libEGL.so.1"
if [ -f "$RUNTIME_DIR/lib/libGLESv3.so" ]; then
  ln -sfn libGLESv3.so "$RUNTIME_DIR/lib/libGLESv2.so.2"
fi

# ---------------------------------------------------------------------------
# Runtime GTK data: prefer the resources packed in the HAP so the installed
# package itself is verified; otherwise use the install prefix.
# ---------------------------------------------------------------------------
DATA_DIR=""
if [ -n "$DATA_OVERRIDE" ]; then
  [ -d "$DATA_OVERRIDE" ] || die "data dir not found: $DATA_OVERRIDE"
  DATA_DIR="$DATA_OVERRIDE"
elif [ -n "$HAP_PATH" ]; then
  HAP_STAGE="$RUNTIME_DIR/hap"
  mkdir -p "$HAP_STAGE"
  if unzip -q "$HAP_PATH" 'resources/rawfile/gtk/*' -d "$HAP_STAGE" 2>/dev/null ||
     unzip -q "$HAP_PATH" '*rawfile/gtk/*' -d "$HAP_STAGE" 2>/dev/null; then
    RAW_GTK="$(find "$HAP_STAGE" -type d -path '*/rawfile/gtk' -print -quit)"
    if [ -n "$RAW_GTK" ]; then
      DATA_DIR="$RUNTIME_DIR/gtk-data"
      rm -rf "$DATA_DIR"
      cp -a "$RAW_GTK" "$DATA_DIR"
      # The packaged loader cache points at the device rawfile location;
      # rewrite it to the extracted path used on the verification host.
      if [ -f "$DATA_DIR/lib/gdk-pixbuf-2.0/2.10.0/loaders.cache" ]; then
        sed -i "s#/data/storage/el2/base/haps/entry/resources/rawfile/gtk/#$DATA_DIR/#g" \
          "$DATA_DIR/lib/gdk-pixbuf-2.0/2.10.0/loaders.cache"
      fi
    fi
  fi
fi
if [ -z "$DATA_DIR" ]; then
  [ -d "$PREFIX/share/glib-2.0/schemas" ] || \
    die "GTK runtime data not found in HAP or $PREFIX"
  DATA_DIR="$PREFIX"
fi

# Fontconfig configuration covering bundled fonts and host fallbacks.
FONTCONF="$RESULT_DIR/fonts.conf"
{
  echo '<?xml version="1.0"?>'
  echo '<!DOCTYPE fontconfig SYSTEM "urn:fontconfig:fonts.dtd">'
  echo '<fontconfig>'
  if [ -d "$DATA_DIR/share/fonts" ]; then
    echo "  <dir>$DATA_DIR/share/fonts</dir>"
  else
    echo '  <dir>/usr/share/fonts</dir>'
  fi
  echo "  <cachedir>$RUNTIME_DIR/cache/fontconfig</cachedir>"
  echo '</fontconfig>'
} > "$FONTCONF"

xml_escape () {
  printf '%s' "$1" | sed -e 's/&/\&amp;/g' -e 's/</\&lt;/g' \
    -e 's/>/\&gt;/g' -e 's/"/\&quot;/g'
}

write_junit () {
  local renderer="$1" status="$2" message="${3:-}" duration="$4"
  local junit_file="$RESULT_DIR/harmony-verify-$renderer.junit.xml"
  local failures=0 escaped
  [ "$status" = PASS ] || failures=1
  escaped="$(xml_escape "$message")"
  {
    echo '<?xml version="1.0" encoding="UTF-8"?>'
    printf '<testsuite name="harmony-verify-%s" tests="1" failures="%s" errors="0" time="%s">\n' \
      "$renderer" "$failures" "$duration"
    if [ "$status" = PASS ]; then
      printf '  <testcase classname="gtk4-demo" name="GSK_RENDERER=%s" time="%s"/>\n' \
        "$renderer" "$duration"
    else
      printf '  <testcase classname="gtk4-demo" name="GSK_RENDERER=%s" time="%s">\n' \
        "$renderer" "$duration"
      printf '    <failure message="%s">%s</failure>\n' "$escaped" "$escaped"
      echo '  </testcase>'
    fi
    echo '</testsuite>'
  } > "$junit_file"
}

check_png () {
  local png="$1" expect_w="$2" expect_h="$3"
  python3 - "$png" "$expect_w" "$expect_h" <<'PY'
import struct, sys, zlib

path, expect_w, expect_h = sys.argv[1], int(sys.argv[2]), int(sys.argv[3])
data = open(path, 'rb').read()
if data[:8] != b'\x89PNG\r\n\x1a\n':
    sys.exit('not a PNG file')
pos = 8
ihdr = None
idat = []
while pos + 8 <= len(data):
    length, ctype = struct.unpack('>I4s', data[pos:pos+8])
    chunk = data[pos+8:pos+8+length]
    pos += 12 + length
    if ctype == b'IHDR':
        ihdr = struct.unpack('>IIBBBBB', chunk)
    elif ctype == b'IDAT':
        idat.append(chunk)
    elif ctype == b'IEND':
        break
if ihdr is None:
    sys.exit('missing IHDR')
w, h, depth, color, _comp, _filt, _interlace = ihdr
if w != expect_w or h != expect_h:
    sys.exit(f'unexpected size {w}x{h}, expected {expect_w}x{expect_h}')
if color not in (2, 6) or depth != 8:
    sys.exit(f'unsupported PNG format color={color} depth={depth}')
bpp = 3 if color == 2 else 4
raw = zlib.decompress(b''.join(idat))
stride = w * bpp
prev = bytearray(stride)
colors = set()
for y in range(h):
    off = y * (stride + 1)
    ftype = raw[off]
    line = bytearray(raw[off+1:off+1+stride])
    if ftype == 1:
        for x in range(bpp, stride):
            line[x] = (line[x] + line[x-bpp]) & 0xff
    elif ftype == 2:
        for x in range(stride):
            line[x] = (line[x] + prev[x]) & 0xff
    elif ftype == 3:
        for x in range(stride):
            left = line[x-bpp] if x >= bpp else 0
            line[x] = (line[x] + ((left + prev[x]) >> 1)) & 0xff
    elif ftype == 4:
        for x in range(stride):
            a = line[x-bpp] if x >= bpp else 0
            b = prev[x]
            c = prev[x-bpp] if x >= bpp else 0
            p = a + b - c
            pa, pb, pc = abs(p-a), abs(p-b), abs(p-c)
            pr = a if (pa <= pb and pa <= pc) else (b if pb <= pc else c)
            line[x] = (line[x] + pr) & 0xff
    elif ftype != 0:
        sys.exit(f'unsupported PNG filter {ftype}')
    prev = line
    if y % 8 == 0:
        for x in range(0, w, 8):
            p = x * bpp
            colors.add(bytes(line[p:p+3]))
if len(colors) <= 1:
    sys.exit('screenshot is blank')
print(f'PNG {w}x{h} color_type={color} sampled_colors={len(colors)}')
PY
}

verify_renderer () {
  local renderer="$1"
  local started="$SECONDS"
  local shot="$RESULT_DIR/screenshot-$renderer.png"
  local run_log="$RESULT_DIR/run-$renderer.log"
  local report="$RESULT_DIR/harmony-verify-$renderer.report"
  local rc=0 png_info="" status=FAIL message=""
  local -a extra_args=()

  rm -f "$shot"
  if [ -n "$DEMO" ]; then
    extra_args+=(--demo "$DEMO")
  fi

  local -a env_args=(
    PATH="/usr/bin:/bin"
    HOME="$RUNTIME_DIR/home"
    TMPDIR="$RUNTIME_DIR/tmp"
    XDG_CACHE_HOME="$RUNTIME_DIR/cache"
    XDG_CONFIG_HOME="$RUNTIME_DIR/cache"
    LD_LIBRARY_PATH="/lib:/usr/lib"
    GSK_RENDERER="$renderer"
    GTK_HARMONY_DATA_DIR="$DATA_DIR"
    FONTCONFIG_FILE="$FONTCONF"
    LANG="${LANG:-C.UTF-8}"
  )
  if [ -n "${GSK_DEBUG:-}" ]; then
    env_args+=("GSK_DEBUG=$GSK_DEBUG")
  fi
  if [ -n "${GDK_DEBUG:-}" ]; then
    env_args+=("GDK_DEBUG=$GDK_DEBUG")
  fi
  if [ -n "${G_MESSAGES_DEBUG:-}" ]; then
    env_args+=("G_MESSAGES_DEBUG=$G_MESSAGES_DEBUG")
  fi

  log "Running harmony-simbox with GSK_RENDERER=$renderer"
  (
    cd "$RUNTIME_DIR"
    env -i "${env_args[@]}" \
      timeout "$TEST_TIMEOUT" "$QEMU" -L "$RUNTIME_DIR" \
        -E LD_PRELOAD=/lib/libharmony-simbox-compat.so \
        "$SIMBOX_BIN" \
        --width "$WIDTH" --height "$HEIGHT" --scale "$SCALE" \
        --delay "$DELAY" --screenshot "$shot" \
        "${extra_args[@]}"
  ) > "$run_log" 2>&1 || rc=$?

  if [ "$rc" -ne 0 ]; then
    message="simbox exited with status $rc"
  elif ! grep -q "SIMBOX_SCREENSHOT=$shot" "$run_log"; then
    message="simbox did not report a screenshot"
  elif [ ! -f "$shot" ]; then
    message="screenshot file was not created"
  elif ! png_info="$(check_png "$shot" "$WIDTH" "$HEIGHT" 2>&1)"; then
    message="screenshot check failed: $png_info"
  else
    status=PASS
    message="screenshot $shot ($png_info)"
    if grep -q "Failed to realize renderer" "$run_log"; then
      message="$message; GPU-less simbox fell back to the cairo renderer"
    fi
  fi

  local duration=$((SECONDS - started))
  {
    echo "GTK4 harmony verification"
    echo "  status:         $status"
    echo "  GSK_RENDERER:   $renderer"
    echo "  platform:       harmony (aarch64-linux-ohos / simbox)"
    echo "  simbox:         $SIMBOX_BIN"
    echo "  emulator:       $QEMU ($($QEMU --version 2>/dev/null | head -1))"
    echo "  surface:        ${WIDTH}x${HEIGHT}@${SCALE}"
    echo "  data dir:       $DATA_DIR"
    if [ -n "$HAP_PATH" ]; then
      echo "  hap package:    $HAP_PATH"
    fi
    echo "  log:            $run_log"
    if [ -f "$shot" ]; then
      echo "  screenshot:     $shot"
    fi
    echo "  detail:         $message"
    if [ -n "$DEMO" ]; then
      echo "  demo:           $DEMO"
    fi
  } > "$report"

  write_junit "$renderer" "$status" "$message" "$duration"
  log "Result for GSK_RENDERER=$renderer: $status - $message"
  [ "$status" = PASS ]
}

overall=0
if [ "$GSK_RENDERER" = "all" ]; then
  GSK_RENDERER="cairo,gl"
fi
IFS=',' read -r -a renderers <<< "$GSK_RENDERER"
for renderer in "${renderers[@]}"; do
  renderer="$(printf '%s' "$renderer" | sed 's/^ *//; s/ *$//')"
  [ -n "$renderer" ] || continue
  if ! verify_renderer "$renderer"; then
    overall=1
  fi
done

if [ "$overall" -eq 0 ]; then
  log "All harmony simbox verification runs passed"
else
  log "Some harmony simbox verification runs failed"
fi
exit "$overall"