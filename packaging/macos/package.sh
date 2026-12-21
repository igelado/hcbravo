#!/usr/bin/env bash
# SPDX-License-Identifier: LGPL-2.1-only
# Assembles HCBravo Profile Editor.app and builds both .dmg and .pkg installers for macOS.
# Usage: package.sh <stage_dir> <output_dir> <version>
set -euo pipefail

if [[ $# -ne 3 ]]; then
    echo "Usage: $0 <stage_dir> <output_dir> <version>" >&2
    exit 2
fi

STAGE_DIR="$(cd "$1" && pwd)"
OUTPUT_DIR="$2"
VERSION="$3"
VERSION_NUMERIC="${VERSION%%-*}"
if [[ ! "$VERSION_NUMERIC" =~ ^[0-9]+\.[0-9]+\.[0-9]+$ ]]; then
    VERSION_NUMERIC="0.0.1"
fi

SCRIPT_DIR="$(cd "$(dirname "$0")" && pwd)"
REPO_ROOT="$(cd "$SCRIPT_DIR/../.." && pwd)"
WORK_DIR="$(mktemp -d)"
trap 'rm -rf "$WORK_DIR"' EXIT

mkdir -p "$OUTPUT_DIR"
APP_NAME="HCBravo Profile Editor.app"
APP_DIR="$WORK_DIR/$APP_NAME"
mkdir -p "$APP_DIR/Contents/MacOS" "$APP_DIR/Contents/Resources"

if [[ -d "$STAGE_DIR/hcbravo-profile-editor.app" ]]; then
    cp -R "$STAGE_DIR/hcbravo-profile-editor.app/." "$APP_DIR/"
    mkdir -p "$APP_DIR/Contents/MacOS" "$APP_DIR/Contents/Resources"
else
    cp "$STAGE_DIR/bin/hcbravo-profile-editor" "$APP_DIR/Contents/MacOS/"
    cp "$STAGE_DIR/bin/hcbravo-install" "$APP_DIR/Contents/MacOS/"
    cp "$STAGE_DIR/bin/hcbravo-validate" "$APP_DIR/Contents/MacOS/"
    cp -R "$STAGE_DIR/share/hcbravo/payload" "$APP_DIR/Contents/Resources/payload"
fi

chmod +x "$APP_DIR/Contents/MacOS/hcbravo-profile-editor" \
         "$APP_DIR/Contents/MacOS/hcbravo-install" \
         "$APP_DIR/Contents/MacOS/hcbravo-validate"

sed -e "s/@HCBRAVO_VERSION@/$VERSION/g" \
    -e "s/@HCBRAVO_VERSION_NUMERIC@/$VERSION_NUMERIC/g" \
    "$SCRIPT_DIR/Info.plist.in" > "$APP_DIR/Contents/Info.plist"

if [[ -f "$SCRIPT_DIR/hcbravo.icns" ]]; then
    cp "$SCRIPT_DIR/hcbravo.icns" "$APP_DIR/Contents/Resources/hcbravo.icns"
fi

if [[ -f "$REPO_ROOT/LICENSE.md" ]]; then
    cp "$REPO_ROOT/LICENSE.md" "$APP_DIR/Contents/Resources/LICENSE.md"
fi

# Optional codesign when signing identity is provided via environment variable.
if [[ -n "${APPLE_SIGN_IDENTITY:-}" ]]; then
    echo "Signing application bundle and plugin binary..."
    XPL="$APP_DIR/Contents/Resources/payload/Resources/plugins/hcbravo/mac_x64/hcbravo.xpl"
    if [[ -f "$XPL" ]]; then
        codesign --force --options runtime --timestamp --sign "$APPLE_SIGN_IDENTITY" "$XPL"
    fi
    for bin in hcbravo-install hcbravo-validate hcbravo-profile-editor; do
        codesign --force --options runtime --timestamp --sign "$APPLE_SIGN_IDENTITY" \
            "$APP_DIR/Contents/MacOS/$bin"
    done
    codesign --force --options runtime --timestamp --sign "$APPLE_SIGN_IDENTITY" "$APP_DIR"
else
    echo "APPLE_SIGN_IDENTITY not set; producing unsigned macOS bundles."
fi

# Build .dmg
DMG_STAGE="$WORK_DIR/dmg"
mkdir -p "$DMG_STAGE"
cp -R "$APP_DIR" "$DMG_STAGE/$APP_NAME"
ln -s /Applications "$DMG_STAGE/Applications"
DMG_OUT="$OUTPUT_DIR/HCBravo-${VERSION}-macos-universal.dmg"
rm -f "$DMG_OUT"
hdiutil create -volname "HCBravo ${VERSION}" -srcfolder "$DMG_STAGE" -ov -format UDZO "$DMG_OUT"

# Build .pkg
PKG_ROOT="$WORK_DIR/pkgroot"
PKG_SCRIPTS="$WORK_DIR/scripts"
mkdir -p "$PKG_ROOT/Applications" "$PKG_SCRIPTS"
cp -R "$APP_DIR" "$PKG_ROOT/Applications/$APP_NAME"
cp "$SCRIPT_DIR/postinstall" "$PKG_SCRIPTS/postinstall"
chmod +x "$PKG_SCRIPTS/postinstall"

COMPONENT_PKG="$WORK_DIR/hcbravo-component.pkg"
pkgbuild \
    --root "$PKG_ROOT" \
    --scripts "$PKG_SCRIPTS" \
    --identifier "org.hcbravo.pkg" \
    --version "$VERSION_NUMERIC" \
    --install-location "/" \
    "$COMPONENT_PKG"

PKG_OUT="$OUTPUT_DIR/HCBravo-${VERSION}-macos-universal.pkg"
rm -f "$PKG_OUT"
PRODUCTBUILD_ARGS=(--package "$COMPONENT_PKG")
if [[ -n "${APPLE_INSTALLER_SIGN_IDENTITY:-}" ]]; then
    PRODUCTBUILD_ARGS+=(--sign "$APPLE_INSTALLER_SIGN_IDENTITY")
fi
productbuild "${PRODUCTBUILD_ARGS[@]}" "$PKG_OUT"

# Optional notarization when credentials are configured.
if [[ -n "${APPLE_NOTARY_KEYCHAIN_PROFILE:-}" ]]; then
    for artifact in "$DMG_OUT" "$PKG_OUT"; do
        echo "Notarizing $(basename "$artifact")..."
        xcrun notarytool submit "$artifact" --keychain-profile "$APPLE_NOTARY_KEYCHAIN_PROFILE" --wait
        xcrun stapler staple "$artifact"
    done
elif [[ -n "${APPLE_ID:-}" && -n "${APPLE_TEAM_ID:-}" && -n "${APPLE_APP_PASSWORD:-}" ]]; then
    for artifact in "$DMG_OUT" "$PKG_OUT"; do
        echo "Notarizing $(basename "$artifact")..."
        xcrun notarytool submit "$artifact" \
            --apple-id "$APPLE_ID" \
            --team-id "$APPLE_TEAM_ID" \
            --password "$APPLE_APP_PASSWORD" \
            --wait
        xcrun stapler staple "$artifact"
    done
fi

echo "Built:"
ls -lh "$DMG_OUT" "$PKG_OUT"
