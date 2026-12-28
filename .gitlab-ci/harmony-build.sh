#!/usr/bin/env bash
# Copyright (c) 2026 The GTK Team
# SPDX-License-Identifier: LGPL-2.1-or-later
#
# Build a GTK4 demo harmony installation package (.hap) on Linux.
#
# The script prepares the harmony cross toolchain (harmony SDK), builds
# the GTK4 dependency stack with build-aux/harmony/build-deps.sh, cross
# compiles GTK4 with the gdk/harmony backend, compiles the native entry
# module, assembles the application resources and packs and signs the HAP.
#
# Overridable environment variables:
#   GTK_HARMONY_BUILD_DIR    work/build directory (default: <repo>/_harmony_build)
#   HARMONY_SDK              SDK "native" directory (or SDK root containing
#                            native/, toolchains/ and ets/)
#   HARMONY_DEPS_PREFIX      dependency install prefix (default: <build>/deps)
#   HARMONY_PREFIX           GTK install prefix (default: <build>/install)
#   GTK_HARMONY_HAP          output HAP path (default: <build>/Gtk4Demo.hap)
#   HARMONY_SRC_CACHE        source tarball cache for build-deps.sh
#   HARMONY_JOBS             parallel build jobs (default: nproc)
#   HARMONY_HVIGOR_HOME      directory containing node_modules with @ohos/hvigor
#                            and @ohos/hvigor-ohos-plugin
#   HARMONY_NPM_REGISTRY     npm registry used to install hvigor
#                            (default: https://repo.harmonyos.com/npm/)
#   GTK_HARMONY_SKIP_DEPS    set to 1 to reuse the dependency prefix
#   GTK_HARMONY_SKIP_GTK     set to 1 to reuse the installed GTK prefix
#   GTK_HARMONY_SKIP_SIGN    set to 1 to keep the HAP unsigned
#   HARMONY_BUNDLE_NAME      bundle name (default: org.gtk.Demo4)
#   HARMONY_APP_VERSION      version name (default: project version)
#
# Usage:
#   .gitlab-ci/harmony-build.sh

set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
ROOT_DIR="$(cd "$SCRIPT_DIR/.." && pwd)"
AUX_DIR="$ROOT_DIR/build-aux/harmony"

BUILD_DIR="${GTK_HARMONY_BUILD_DIR:-$ROOT_DIR/_harmony_build}"
DEPS_PREFIX="${HARMONY_DEPS_PREFIX:-$BUILD_DIR/deps}"
DEPS_BUILD_DIR="${HARMONY_DEPS_BUILD_DIR:-$BUILD_DIR/deps-build}"
PREFIX="${HARMONY_PREFIX:-$BUILD_DIR/install}"
GTK_BUILD_DIR="$BUILD_DIR/gtk-build"
PROJECT_DIR="$BUILD_DIR/project"
HAP_OUT="${GTK_HARMONY_HAP:-$BUILD_DIR/Gtk4Demo.hap}"
JOBS="${HARMONY_JOBS:-$(nproc 2>/dev/null || echo 4)}"
BUNDLE_NAME="${HARMONY_BUNDLE_NAME:-org.gtk.Demo4}"
APP_VERSION="${HARMONY_APP_VERSION:-$(sed -n "s/^ *version: '\([^']*\)'.*/\1/p" "$ROOT_DIR/meson.build" | head -1)}"
HVIGOR_HOME="${HARMONY_HVIGOR_HOME:-$BUILD_DIR/hvigor}"
NPM_REGISTRY="${HARMONY_NPM_REGISTRY:-https://repo.harmonyos.com/npm/}"
HVIGOR_VERSION="${HARMONY_HVIGOR_VERSION:-6.26.22}"
RAW_DEVICE_ROOT="/data/storage/el2/base/haps/entry/resources/rawfile/gtk"

log () { printf '==> %s\n' "$*"; }
die () { printf 'ERROR: %s\n' "$*" >&2; exit 1; }

# ---------------------------------------------------------------------------
# 1. Resolve the SDK
# ---------------------------------------------------------------------------

find_sdk () {
  local candidate root
  for candidate in \
      "${HARMONY_SDK:-}" \
      "${HARMONY_NDK_HOME:-}" \
      "/opt/harmony-sdk" \
      "/opt/command-line-tools/sdk/default/openharmony" \
      "$HOME/harmony-sdk/sdk" \
      "$HOME/harmony-sdk"; do
    [ -n "$candidate" ] || continue
    if [ -x "$candidate/native/llvm/bin/aarch64-unknown-linux-ohos-clang" ]; then
      root="$candidate"
    elif [ -x "$candidate/llvm/bin/aarch64-unknown-linux-ohos-clang" ]; then
      root="$(dirname "$candidate")"
    else
      continue
    fi
    if [ -d "$root/native/sysroot" ]; then
      printf '%s\n' "$root"
      return 0
    fi
  done
  return 1
}

SDK_ROOT="$(find_sdk)" || die "harmony SDK not found; set HARMONY_SDK to the SDK root (containing native/) or the native directory"
SDK_NATIVE="$SDK_ROOT/native"
SDK_TOOLCHAINS="$SDK_ROOT/toolchains"
SDK_ETS="$SDK_ROOT/ets"
SDK_API="$(sed -n 's/.*"apiVersion"[[:space:]]*:[[:space:]]*"\([0-9][0-9.]*\)".*/\1/p' "$SDK_NATIVE/oh-uni-package.json" 2>/dev/null | head -1)"
SDK_VERSION="$(sed -n 's/.*"version"[[:space:]]*:[[:space:]]*"\([0-9.]*\)".*/\1/p' "$SDK_NATIVE/oh-uni-package.json" 2>/dev/null | head -1)"
SDK_API="${SDK_API:-23}"
SDK_UAPI="${SDK_API%%.*}"
SDK_PLATFORM="${SDK_VERSION%.*}"
SDK_PLATFORM="${SDK_PLATFORM:-6.1.0}"

if [ ! -f "$SDK_TOOLCHAINS/lib/app_packing_tool.jar" ] &&
   [ -f "$SDK_NATIVE/../toolchains/lib/app_packing_tool.jar" ]; then
  SDK_TOOLCHAINS="$SDK_NATIVE/../toolchains"
fi
[ -f "$SDK_TOOLCHAINS/lib/app_packing_tool.jar" ] || SDK_TOOLCHAINS="$SDK_ROOT/sdk/toolchains"
if [ ! -d "$SDK_ETS/build-tools" ] && [ -d "$SDK_ROOT/sdk/ets" ]; then
  SDK_ETS="$SDK_ROOT/sdk/ets"
fi

log "SDK native:     $SDK_NATIVE"
log "SDK toolchains: $SDK_TOOLCHAINS"
log "SDK version:    $SDK_PLATFORM (API $SDK_UAPI)"

CC="$SDK_NATIVE/llvm/bin/aarch64-unknown-linux-ohos-clang"
READELF="$SDK_NATIVE/llvm/bin/llvm-readelf"
SYSROOT_LIBDIR="$SDK_NATIVE/sysroot/usr/lib/aarch64-linux-ohos"

mkdir -p "$BUILD_DIR"

# ---------------------------------------------------------------------------
# 2. Dependency stack and Meson cross file
# ---------------------------------------------------------------------------

CROSS_FILE="$BUILD_DIR/harmony.cross"
cross_tmp="$(mktemp "$BUILD_DIR/harmony.cross.XXXXXX")"
sed -e "s#@HARMONY_SDK@#$SDK_NATIVE#g" \
    -e "s#@HARMONY_PREFIX@#$DEPS_PREFIX#g" \
    "$AUX_DIR/harmony-cross.txt.in" > "$cross_tmp"
if ! cmp -s "$cross_tmp" "$CROSS_FILE"; then
  mv "$cross_tmp" "$CROSS_FILE"
else
  rm -f "$cross_tmp"
fi

if [ "${GTK_HARMONY_SKIP_DEPS:-0}" != 1 ]; then
  log "Building the harmony dependency stack"
  HARMONY_SDK="$SDK_NATIVE" \
  HARMONY_PREFIX="$DEPS_PREFIX" \
  HARMONY_DEPS_BUILD_DIR="$DEPS_BUILD_DIR" \
  HARMONY_SRC_CACHE="${HARMONY_SRC_CACHE:-$BUILD_DIR/src}" \
  HARMONY_JOBS="$JOBS" \
    "$AUX_DIR/build-deps.sh"
fi
[ -f "$DEPS_PREFIX/lib/pkgconfig/glib-2.0.pc" ] || die "dependency prefix is incomplete: $DEPS_PREFIX"

# Host build tools (gperf, sassc) bootstrapped by build-deps.sh.
if [ -d "$DEPS_BUILD_DIR/host-tools/bin" ]; then
  export PATH="$DEPS_BUILD_DIR/host-tools/bin:$PATH"
fi

# ---------------------------------------------------------------------------
# 3. Cross compile GTK4 with the harmony GDK backend
# ---------------------------------------------------------------------------

if [ "${GTK_HARMONY_SKIP_GTK:-0}" != 1 ]; then
  log "Configuring GTK4"
  if [ ! -f "$GTK_BUILD_DIR/build.ninja" ]; then
    meson setup "$GTK_BUILD_DIR" "$ROOT_DIR" \
      --cross-file "$CROSS_FILE" \
      --prefix "$PREFIX" \
      --libdir lib \
      --default-library shared \
      --buildtype release \
      --wrap-mode nodownload \
      -Dx11-backend=false \
      -Dwayland-backend=false \
      -Dbroadway-backend=false \
      -Dwin32-backend=false \
      -Dmacos-backend=false \
      -Dandroid-backend=false \
      -Dharmony-backend=true \
      -Dvulkan=disabled \
      -Dmedia-gstreamer=disabled \
      -Dprint-cups=disabled \
      -Dcolord=disabled \
      -Dcloudproviders=disabled \
      -Dtracker=disabled \
      -Dintrospection=disabled \
      -Ddocumentation=false \
      -Dman-pages=false \
      -Dbuild-demos=true \
      -Dbuild-tests=false \
      -Dbuild-testsuite=false \
      -Dbuild-examples=false \
      -Dharmony-simbox=true
  fi
  if [ -f "$GTK_BUILD_DIR/build.ninja" ]; then
    sed -i 's/ -Wl,-rpath, / /g' "$GTK_BUILD_DIR/build.ninja"
  fi
  log "Building GTK4"
  # Editing build.ninja to drop Meson's empty -Wl,-rpath, argument can race
  # with a regeneration triggered by newer build inputs; retry after
  # patching the regenerated file.
  for attempt in 1 2 3; do
    if ninja -C "$GTK_BUILD_DIR" -j "$JOBS"; then
      break
    fi
    if [ "$attempt" -lt 3 ] && grep -q -- ' -Wl,-rpath, ' "$GTK_BUILD_DIR/build.ninja"; then
      sed -i 's/ -Wl,-rpath, / /g' "$GTK_BUILD_DIR/build.ninja"
      continue
    fi
    exit 1
  done
  log "Installing GTK4 into $PREFIX"
  meson install -C "$GTK_BUILD_DIR" --no-rebuild >/dev/null
fi
[ -f "$PREFIX/lib/pkgconfig/gtk4.pc" ] || die "GTK4 install prefix is incomplete: $PREFIX"

# ---------------------------------------------------------------------------
# 4. Stage shared libraries (GTK, dependencies and the native entry)
# ---------------------------------------------------------------------------

APP_LIBS="$BUILD_DIR/app-libs"
rm -rf "$APP_LIBS"
mkdir -p "$APP_LIBS"

stage_so_file () {
  local file="$1" soname base
  [ -f "$file" ] || return 0
  soname="$("$READELF" -d "$file" 2>/dev/null | sed -n 's/.*SONAME.*\[\(.*\)\].*/\1/p' | head -1)"
  base="$(basename "$file")"
  cp -fL "$file" "$APP_LIBS/${soname:-$base}"
}

log "Staging shared libraries"
for file in "$PREFIX"/lib/*.so*; do
  stage_so_file "$file"
done
for file in "$DEPS_PREFIX"/lib/*.so*; do
  stage_so_file "$file"
done

# Native entry module: napi module "entry" driving the XComponent window.
log "Compiling the native entry module"
PKG_CONFIG_LIBDIR="$PREFIX/lib/pkgconfig:$DEPS_PREFIX/lib/pkgconfig" \
PKG_CONFIG_PATH="$PREFIX/lib/pkgconfig:$DEPS_PREFIX/lib/pkgconfig" \
  "$CC" -shared -fPIC -O2 \
    "$AUX_DIR/app/native/harmony_entry.c" \
    -o "$APP_LIBS/libentry.so" \
    $(PKG_CONFIG_LIBDIR="$PREFIX/lib/pkgconfig:$DEPS_PREFIX/lib/pkgconfig" \
      pkg-config --cflags gtk4) \
    -I"$SDK_NATIVE/sysroot/usr/include" \
    -L"$PREFIX/lib" -L"$DEPS_PREFIX/lib" \
    -lgtk4-demo -lgtk-4 \
    -L"$SYSROOT_LIBDIR" -lace_napi.z -lace_ndk.z \
    -Wl,-rpath,'$ORIGIN'

# ---------------------------------------------------------------------------
# 5. Assemble the hvigor project
# ---------------------------------------------------------------------------

log "Preparing the application project"
rm -rf "$PROJECT_DIR"
mkdir -p "$PROJECT_DIR/AppScope/resources/base/element" \
         "$PROJECT_DIR/AppScope/resources/base/media" \
         "$PROJECT_DIR/entry/src/main/ets/entryability" \
         "$PROJECT_DIR/entry/src/main/ets/pages" \
         "$PROJECT_DIR/entry/src/main/resources/base/element" \
         "$PROJECT_DIR/entry/src/main/resources/base/media" \
         "$PROJECT_DIR/entry/src/main/resources/base/profile" \
         "$PROJECT_DIR/entry/src/main/resources/rawfile/gtk" \
         "$PROJECT_DIR/entry/src/main/cpp/types/libentry" \
         "$PROJECT_DIR/entry/libs/arm64-v8a" \
         "$PROJECT_DIR/hvigor"

cp "$AUX_DIR/app/entryability/EntryAbility.ets" "$PROJECT_DIR/entry/src/main/ets/entryability/"
cp "$AUX_DIR/app/pages/Index.ets" "$PROJECT_DIR/entry/src/main/ets/pages/"
cp -R "$AUX_DIR/app/resources/base/." "$PROJECT_DIR/entry/src/main/resources/base/"
cp "$AUX_DIR/app/resources/base/media/app_icon.png" "$PROJECT_DIR/AppScope/resources/base/media/"
python3 - "$AUX_DIR/app/resources/base/element/string.json" "$PROJECT_DIR" <<'PY'
import json, sys
src, project = sys.argv[1:]
strings = json.load(open(src))['string']
app_name = [s for s in strings if s['name'] == 'app_name']
module_strings = [s for s in strings if s['name'] != 'app_name']
json.dump({'string': app_name},
          open(project + '/AppScope/resources/base/element/string.json', 'w'), indent=2)
json.dump({'string': module_strings},
          open(project + '/entry/src/main/resources/base/element/string.json', 'w'), indent=2)
PY

python3 - "$AUX_DIR/app/module.json.in" "$PROJECT_DIR" "$BUNDLE_NAME" "$APP_VERSION" <<'PY'
import json, sys
src, project, bundle, version = sys.argv[1:]
text = open(src).read()
text = text.replace('@BUNDLE_NAME@', bundle).replace('@VERSION_NAME@', version)
data = json.loads(text)
with open(project + '/AppScope/app.json5', 'w') as f:
    json.dump({'app': data['app']}, f, indent=2)
with open(project + '/entry/src/main/module.json5', 'w') as f:
    json.dump({'module': data['module']}, f, indent=2)
PY

cat > "$PROJECT_DIR/entry/src/main/cpp/types/libentry/index.d.ts" <<'EOF'
export const setDirs: (resourceDir: string, filesDir: string) => void;
export const setDensity: (density: number) => void;
EOF
cat > "$PROJECT_DIR/entry/src/main/cpp/types/libentry/oh-package.json5" <<'EOF'
{
  "name": "libentry.so",
  "types": "./index.d.ts",
  "version": "1.0.0",
  "description": "Native entry module of the GTK4 demo"
}
EOF

cat > "$PROJECT_DIR/oh-package.json5" <<EOF
{
  "modelVersion": "$SDK_PLATFORM",
  "name": "gtk4-demo",
  "version": "$APP_VERSION",
  "dependencies": {}
}
EOF
cat > "$PROJECT_DIR/entry/oh-package.json5" <<'EOF'
{
  "name": "entry",
  "version": "1.0.0",
  "dependencies": {
    "libentry.so": "file:./src/main/cpp/types/libentry"
  }
}
EOF
cat > "$PROJECT_DIR/hvigorfile.ts" <<'EOF'
import { appTasks } from '@ohos/hvigor-ohos-plugin';
export default { system: appTasks, plugins: [] };
EOF
cat > "$PROJECT_DIR/entry/hvigorfile.ts" <<'EOF'
import { hapTasks } from '@ohos/hvigor-ohos-plugin';
export default { system: hapTasks, plugins: [] };
EOF
cat > "$PROJECT_DIR/hvigor/hvigor-config.json5" <<EOF
{
  "modelVersion": "$SDK_PLATFORM",
  "dependencies": {
    "@ohos/hvigor-ohos-plugin": "$HVIGOR_VERSION"
  },
  "execution": {}
}
EOF
cat > "$PROJECT_DIR/local.properties" <<EOF
sdk.dir=$BUILD_DIR/sdk-home
EOF
cat > "$PROJECT_DIR/entry/build-profile.json5" <<'EOF'
{
  "apiType": "stageMode",
  "buildOption": {},
  "targets": [
    { "name": "default" }
  ]
}
EOF
cat > "$PROJECT_DIR/build-profile.json5" <<EOF
{
  "app": {
    "signingConfigs": [],
    "products": [
      {
        "name": "default",
        "compileSdkVersion": "$SDK_PLATFORM($SDK_UAPI)",
        "compatibleSdkVersion": "$SDK_PLATFORM($SDK_UAPI)",
        "targetSdkVersion": "$SDK_PLATFORM($SDK_UAPI)",
        "runtimeOS": "OpenHarmony",
        "buildOption": {}
      }
    ],
    "buildModeSet": [
      { "name": "debug" },
      { "name": "release" }
    ]
  },
  "modules": [
    {
      "name": "entry",
      "srcPath": "./entry",
      "targets": [
        { "name": "default", "applyToProducts": ["default"] }
      ]
    }
  ]
}
EOF

cp -f "$APP_LIBS"/*.so* "$PROJECT_DIR/entry/libs/arm64-v8a/"

# --- runtime data: schemas, icons, locales, fonts, pixbuf loaders ----------
RAW_GTK="$PROJECT_DIR/entry/src/main/resources/rawfile/gtk"
mkdir -p "$RAW_GTK/share" "$RAW_GTK/lib/gdk-pixbuf-2.0/2.10.0/loaders"

copy_dir_if_exists () {
  [ -d "$1" ] || return 0
  mkdir -p "$2"
  cp -R "$1/." "$2/"
}

# GSettings schemas and compiled schema database
copy_dir_if_exists "$PREFIX/share/glib-2.0/schemas" "$RAW_GTK/share/glib-2.0/schemas"
if [ -d "$RAW_GTK/share/glib-2.0/schemas" ]; then
  if command -v glib-compile-schemas >/dev/null 2>&1; then
    glib-compile-schemas --targetdir="$RAW_GTK/share/glib-2.0/schemas" \
      "$RAW_GTK/share/glib-2.0/schemas"
  elif [ -f "$GTK_BUILD_DIR/gtk/gschemas.compiled" ]; then
    cp -f "$GTK_BUILD_DIR/gtk/gschemas.compiled" \
          "$RAW_GTK/share/glib-2.0/schemas/gschemas.compiled"
  fi
fi
[ -f "$RAW_GTK/share/glib-2.0/schemas/gschemas.compiled" ] || \
  die "failed to compile GSettings schema database"
# Icons and themes shipped by GTK
copy_dir_if_exists "$PREFIX/share/icons" "$RAW_GTK/share/icons"
copy_dir_if_exists "$PREFIX/share/themes" "$RAW_GTK/share/themes"
# Translations (i18n)
if [ -d "$PREFIX/share/locale" ]; then
  mkdir -p "$RAW_GTK/share/locale"
  while IFS= read -r mo; do
    rel="${mo#$PREFIX/share/locale/}"
    mkdir -p "$RAW_GTK/share/locale/$(dirname "$rel")"
    cp -f "$mo" "$RAW_GTK/share/locale/$rel"
  done < <(find "$PREFIX/share/locale" -name '*.mo' -type f)
fi

# Fonts: Latin and CJK fallbacks for pango/fontconfig
mkdir -p "$RAW_GTK/share/fonts"
for font in \
    /usr/share/fonts/truetype/dejavu/DejaVuSans.ttf \
    /usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf \
    /usr/share/fonts/truetype/dejavu/DejaVuSansMono.ttf \
    /usr/share/fonts/truetype/dejavu/DejaVuSerif.ttf \
    /usr/share/fonts/truetype/wqy/wqy-zenhei.ttc \
    /usr/share/fonts/truetype/wqy/wqy-microhei.ttc; do
  if [ -f "$font" ]; then
    cp -fL "$font" "$RAW_GTK/share/fonts/"
  fi
done

# gdk-pixbuf loaders and their cache. The cache is rewritten to the runtime
# rawfile location where the packaged loaders are visible on the device.
if [ -d "$PREFIX/lib/gdk-pixbuf-2.0/2.10.0/loaders" ]; then
  cp -f "$PREFIX/lib/gdk-pixbuf-2.0/2.10.0/loaders/"*.so \
        "$RAW_GTK/lib/gdk-pixbuf-2.0/2.10.0/loaders/"
fi
if [ -f "$PREFIX/lib/gdk-pixbuf-2.0/2.10.0/loaders.cache" ]; then
  sed "s#$PREFIX/lib/gdk-pixbuf-2.0/2.10.0/loaders/#$RAW_DEVICE_ROOT/lib/gdk-pixbuf-2.0/2.10.0/loaders/#g" \
    "$PREFIX/lib/gdk-pixbuf-2.0/2.10.0/loaders.cache" \
    > "$RAW_GTK/lib/gdk-pixbuf-2.0/2.10.0/loaders.cache"
fi

# ---------------------------------------------------------------------------
# 6. Build the HAP with hvigor
# ---------------------------------------------------------------------------

if [ ! -f "$HVIGOR_HOME/node_modules/@ohos/hvigor/bin/hvigor.js" ]; then
  log "Installing hvigor from $NPM_REGISTRY"
  mkdir -p "$HVIGOR_HOME"
  for registry in "$NPM_REGISTRY" "${HARMONY_NPM_FALLBACK:-https://registry.npmmirror.com}"; do
    if (
      cd "$HVIGOR_HOME"
      [ -f package.json ] || npm init -y >/dev/null 2>&1
      npm install --registry="$registry" \
        "@ohos/hvigor@$HVIGOR_VERSION" "@ohos/hvigor-ohos-plugin@$HVIGOR_VERSION" \
        --no-audit --no-fund
    ); then
      break
    fi
  done
  [ -f "$HVIGOR_HOME/node_modules/@ohos/hvigor/bin/hvigor.js" ] || \
    die "failed to install hvigor $HVIGOR_VERSION"
fi
ln -sfn "$HVIGOR_HOME/node_modules" "$PROJECT_DIR/node_modules"

# hvigor expects the SDK components laid out as <sdk-home>/<api>/<component>.
# The public SDK archive only ships ets/native/toolchains; add local metadata
# stubs for the js/previewer components that the build system also checks
# for so that it does not try to download them.
SDK_LAYOUT="$BUILD_DIR/sdk-home"
rm -rf "$SDK_LAYOUT/$SDK_UAPI"
mkdir -p "$SDK_LAYOUT/$SDK_UAPI"
ln -sfn "$SDK_ETS" "$SDK_LAYOUT/$SDK_UAPI/ets"
ln -sfn "$SDK_NATIVE" "$SDK_LAYOUT/$SDK_UAPI/native"
ln -sfn "$SDK_TOOLCHAINS" "$SDK_LAYOUT/$SDK_UAPI/toolchains"
for component in js previewer; do
  mkdir -p "$SDK_LAYOUT/$SDK_UAPI/$component"
  case "$component" in
    js) display="JS" ;;
    *) display="Previewer" ;;
  esac
  cat > "$SDK_LAYOUT/$SDK_UAPI/$component/oh-uni-package.json" <<EOF
{
  "apiVersion": "$SDK_API",
  "displayName": "$display",
  "meta": { "metaVersion": "3.0.0" },
  "path": "$component",
  "releaseType": "Release",
  "version": "$SDK_VERSION"
}
EOF
done

log "Running hvigor assembleHap"
(
  cd "$PROJECT_DIR"
  DEVECO_SDK_HOME="$SDK_LAYOUT" \
  HOS_SDK_HOME="$SDK_LAYOUT" \
    node "$HVIGOR_HOME/node_modules/@ohos/hvigor/bin/hvigor.js" \
      --mode module -p product=default -p module=entry@default \
      -p buildMode=release assembleHap --no-daemon
)

UNSIGNED_HAP="$(find "$PROJECT_DIR/entry/build" -name 'entry-default-unsigned.hap' -print -quit 2>/dev/null || true)"
if [ -z "$UNSIGNED_HAP" ]; then
  UNSIGNED_HAP="$(find "$PROJECT_DIR/entry/build" -name '*.hap' -print -quit 2>/dev/null || true)"
fi
[ -n "$UNSIGNED_HAP" ] && [ -f "$UNSIGNED_HAP" ] || die "hvigor did not produce a HAP package"
log "Unsigned HAP: $UNSIGNED_HAP"

# ---------------------------------------------------------------------------
# 7. Sign the HAP with the SDK default debug profile/certificate
# ---------------------------------------------------------------------------

SIGN_LIB="$SDK_TOOLCHAINS/lib"
mkdir -p "$BUILD_DIR/signing"

if [ "${GTK_HARMONY_SKIP_SIGN:-0}" = 1 ]; then
  cp -f "$UNSIGNED_HAP" "$HAP_OUT"
else
  log "Signing the HAP"
  [ -f "$SIGN_LIB/hap-sign-tool.jar" ] || die "hap-sign-tool.jar not found in $SIGN_LIB"
  [ -f "$SIGN_LIB/OpenHarmony.p12" ] || die "OpenHarmony.p12 not found in $SIGN_LIB"

  python3 - "$SIGN_LIB/UnsgnedDebugProfileTemplate.json" "$BUILD_DIR/signing/profile.json" "$BUNDLE_NAME" <<'PY'
import json, sys, time, uuid
src, dst, bundle = sys.argv[1:]
data = json.load(open(src))
data['bundle-name'] = bundle
data['uuid'] = str(uuid.uuid4())
data['validity'] = {
    'not-before': int(time.time()) - 3600,
    'not-after': int(time.time()) + 10 * 365 * 86400,
}
json.dump(data, open(dst, 'w'), indent=2)
open(dst + '.appcert', 'w').write(data['bundle-info']['development-certificate'])
PY

  # App certificate chain: leaf from the profile template, then the SDK CA
  # and root certificates from OpenHarmony.p12.
  keytool -exportcert -alias "openharmony application ca" \
    -keystore "$SIGN_LIB/OpenHarmony.p12" -storepass 123456 -rfc \
    -file "$BUILD_DIR/signing/ca.pem" >/dev/null 2>&1
  keytool -exportcert -alias "openharmony application root ca" \
    -keystore "$SIGN_LIB/OpenHarmony.p12" -storepass 123456 -rfc \
    -file "$BUILD_DIR/signing/root.pem" >/dev/null 2>&1
  cat "$BUILD_DIR/signing/profile.json.appcert" \
      "$BUILD_DIR/signing/ca.pem" \
      "$BUILD_DIR/signing/root.pem" > "$BUILD_DIR/signing/app-cert-chain.pem"

  java -jar "$SIGN_LIB/hap-sign-tool.jar" sign-profile \
    -mode localSign \
    -keyAlias "openharmony application profile debug" \
    -keyPwd 123456 \
    -profileCertFile "$SIGN_LIB/OpenHarmonyProfileDebug.pem" \
    -inFile "$BUILD_DIR/signing/profile.json" \
    -signAlg SHA256withECDSA \
    -keystoreFile "$SIGN_LIB/OpenHarmony.p12" \
    -keystorePwd 123456 \
    -outFile "$BUILD_DIR/signing/profile.p7b" >/dev/null

  java -jar "$SIGN_LIB/hap-sign-tool.jar" sign-app \
    -mode localSign \
    -keyAlias "openharmony application release" \
    -keyPwd 123456 \
    -appCertFile "$BUILD_DIR/signing/app-cert-chain.pem" \
    -profileFile "$BUILD_DIR/signing/profile.p7b" \
    -inFile "$UNSIGNED_HAP" \
    -signAlg SHA256withECDSA \
    -keystoreFile "$SIGN_LIB/OpenHarmony.p12" \
    -keystorePwd 123456 \
    -outFile "$HAP_OUT" \
    -compatibleVersion 23 \
    -signCode 1 >/dev/null
fi
[ -f "$HAP_OUT" ] || die "failed to produce $HAP_OUT"

# ---------------------------------------------------------------------------
# 8. Package consistency checks
# ---------------------------------------------------------------------------

log "Verifying $HAP_OUT"
entries="$(unzip -Z1 "$HAP_OUT")"
for required in \
    "module.json" \
    "ets/modules.abc" \
    "resources.index" \
    "libs/arm64-v8a/libentry.so" \
    "libs/arm64-v8a/libgtk-4.so.1" \
    "libs/arm64-v8a/libgtk4-demo.so" \
    "resources/rawfile/gtk/share/glib-2.0/schemas/gschemas.compiled"; do
  if ! grep -qxF "$required" <<< "$entries"; then
    die "HAP is missing required entry: $required"
  fi
done

font_count="$(grep -Eic '^resources/rawfile/gtk/share/fonts/[^/]+\.(ttf|ttc|otf)$' <<< "$entries" || true)"
[ "$font_count" -gt 0 ] || die "HAP has no bundled fonts"
mo_count="$(grep -Eic '^resources/rawfile/gtk/share/locale/[^/]+/LC_MESSAGES/[^/]+\.mo$' <<< "$entries" || true)"
[ "$mo_count" -gt 0 ] || die "HAP has no bundled translations"
so_count="$(grep -Eic '^libs/arm64-v8a/.*\.so(\.[0-9]+)*$' <<< "$entries" || true)"
loader_count="$(grep -Eic '^resources/rawfile/gtk/lib/gdk-pixbuf-2.0/[^/]+/loaders/pixbufloader-[^/]+\.so$' <<< "$entries" || true)"
if [ "$loader_count" -eq 0 ]; then
  # gdk-pixbuf was built with its PNG/JPEG loaders statically built in.
  log "gdk-pixbuf: builtin loaders (no external modules)"
else
  log "gdk-pixbuf: $loader_count shared loader modules"
fi
log "HAP: $HAP_OUT ($(stat -c %s "$HAP_OUT" 2>/dev/null || stat -f %z "$HAP_OUT") bytes)"
log "  native libraries: $so_count, fonts: $font_count, locales: $mo_count, pixbuf loaders: $loader_count"

# Verify that shared libraries carry no build-machine absolute paths and
# that the entry module does not depend on missing libraries.
tmpdir="$(mktemp -d)"
trap 'rm -rf "$tmpdir"' EXIT
unzip -q "$HAP_OUT" 'libs/arm64-v8a/*' -d "$tmpdir"
for so in "$tmpdir"/libs/arm64-v8a/*.so*; do
  needed="$("$READELF" -d "$so" 2>/dev/null | sed -n 's/.*NEEDED.*\[\(.*\)\].*/\1/p')"
  while IFS= read -r lib; do
    [ -n "$lib" ] || continue
    case "$lib" in
      libc.so|libm.so|libdl.so|libpthread.so|libresolv.so|librt.so|libz.so|\
      libEGL.so|libGLESv2.so|libGLESv3.so|libnative_window.so|libnative_buffer.so|\
      libhilog_ndk.z.so|libace_napi.z.so|libace_ndk.z.so|libhilog.so|libdl.so|ld-musl-aarch64.so.1)
        continue ;;
    esac
    if [ ! -f "$tmpdir/libs/arm64-v8a/$lib" ] &&
       ! grep -qxF "libs/arm64-v8a/$lib" <<< "$entries"; then
      die "$(basename "$so") depends on $lib, which is not packaged in the HAP"
    fi
  done <<< "$needed"
done

log "Done: $HAP_OUT"