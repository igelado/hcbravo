#!/usr/bin/env bash
# SPDX-License-Identifier: LGPL-2.1-only
# Builds a Linux x86_64 AppImage from a staged CMake install prefix.
# Usage: package-appimage.sh <stage_dir> <output_dir> <version>
set -euo pipefail

if [[ $# -ne 3 ]]; then
    echo "Usage: $0 <stage_dir> <output_dir> <version>" >&2
    exit 2
fi

STAGE_DIR="$(cd "$1" && pwd)"
OUTPUT_DIR="$2"
VERSION="$3"
SCRIPT_DIR="$(cd "$(dirname "$0")" && pwd)"

APPIMAGETOOL="${APPIMAGETOOL:-appimagetool}"
if ! command -v "$APPIMAGETOOL" >/dev/null 2>&1; then
    echo "Error: appimagetool not found (set APPIMAGETOOL or add it to PATH)." >&2
    exit 1
fi

WORK_DIR="$(mktemp -d)"
trap 'rm -rf "$WORK_DIR"' EXIT

APPDIR="$WORK_DIR/HCBravo.AppDir"
mkdir -p "$APPDIR/usr/bin" \
         "$APPDIR/usr/lib" \
         "$APPDIR/usr/share/hcbravo" \
         "$APPDIR/usr/share/applications" \
         "$APPDIR/usr/share/metainfo" \
         "$APPDIR/usr/share/icons/hicolor/512x512/apps" \
         "$OUTPUT_DIR"

cp "$STAGE_DIR/bin/hcbravo-profile-editor" "$APPDIR/usr/bin/"
cp "$STAGE_DIR/bin/hcbravo-install" "$APPDIR/usr/bin/"
cp "$STAGE_DIR/bin/hcbravo-validate" "$APPDIR/usr/bin/"
cp -R "$STAGE_DIR/share/hcbravo/payload" "$APPDIR/usr/share/hcbravo/payload"
cp "$SCRIPT_DIR/org.hcbravo.profile-editor.desktop" "$APPDIR/usr/share/applications/org.hcbravo.profile-editor.desktop"
cp "$SCRIPT_DIR/org.hcbravo.profile-editor.desktop" "$APPDIR/org.hcbravo.profile-editor.desktop"
cp "$SCRIPT_DIR/org.hcbravo.profile-editor.appdata.xml" "$APPDIR/usr/share/metainfo/org.hcbravo.profile-editor.appdata.xml"
cp "$SCRIPT_DIR/hcbravo.png" "$APPDIR/usr/share/icons/hicolor/512x512/apps/hcbravo.png"
cp "$SCRIPT_DIR/hcbravo.png" "$APPDIR/hcbravo.png"

if [[ -d "$STAGE_DIR/share/licenses" ]]; then
    mkdir -p "$APPDIR/usr/share/licenses"
    cp -R "$STAGE_DIR/share/licenses/." "$APPDIR/usr/share/licenses/"
fi

# Bundle non-core shared libraries (e.g., libcurl) for portability across distros.
# Core ABI/graphics libraries are intentionally left to the host OS.
copy_noncore_deps() {
    local bin="$1"
    ldd "$bin" 2>/dev/null | awk '/=> \// { print $3 }' | while read -r lib; do
        local base
        base="$(basename "$lib")"
        case "$base" in
            linux-vdso*|ld-linux*|libc.so*|libm.so*|libdl.so*|libpthread.so*|librt.so*| \
            libgcc_s.so*|libstdc++.so*|libGL*.so*|libEGL*.so*|libX11*.so*|libxcb*.so*| \
            libXext*.so*|libXau*.so*|libXdmcp*.so*|libwayland*.so*|libxkbcommon*.so*| \
            libdrm*.so*|libudev*.so*|libusb*.so*|libz.so*|libexpat*.so*|libfontconfig*.so*| \
            libfreetype*.so*|libglib*.so*|libgobject*.so*|libgio*.so*|libresolv*.so*)
                continue
                ;;
        esac
        if [[ ! -f "$APPDIR/usr/lib/$base" ]]; then
            cp -L "$lib" "$APPDIR/usr/lib/$base"
        fi
    done
}

for bin in hcbravo-profile-editor hcbravo-install hcbravo-validate; do
    copy_noncore_deps "$APPDIR/usr/bin/$bin"
done

cat > "$APPDIR/AppRun" <<'EOF'
#!/bin/sh
set -eu
HERE="$(dirname "$(readlink -f "$0")")"
export LD_LIBRARY_PATH="$HERE/usr/lib${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"
export HCBRAVO_PAYLOAD_DIR="$HERE/usr/share/hcbravo/payload"

if [ $# -ge 1 ]; then
    case "$1" in
        hcbravo-install|install)
            shift
            exec "$HERE/usr/bin/hcbravo-install" "$@"
            ;;
        hcbravo-validate|validate)
            shift
            exec "$HERE/usr/bin/hcbravo-validate" "$@"
            ;;
    esac
fi

exec "$HERE/usr/bin/hcbravo-profile-editor" "$@"
EOF
chmod +x "$APPDIR/AppRun"

OUT_FILE="$OUTPUT_DIR/HCBravo-${VERSION}-linux-x86_64.AppImage"
rm -f "$OUT_FILE"
ARCH=x86_64 APPIMAGE_EXTRACT_AND_RUN=1 "$APPIMAGETOOL" "$APPDIR" "$OUT_FILE"
echo "Built $OUT_FILE"
