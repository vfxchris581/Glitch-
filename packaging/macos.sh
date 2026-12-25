#!/bin/bash
# Builds the .pkg installer. Usage: packaging/macos.sh <artefacts dir> <output dir>
#
# Without certificates the plugin is ad-hoc signed and the package unsigned, so macOS asks before installing it.
# For public distribution set:
#   APP_IDENTITY="Developer ID Application: ..."  INSTALLER_IDENTITY="Developer ID Installer: ..."
#   NOTARY_PROFILE=<name stored with: xcrun notarytool store-credentials>
set -euo pipefail

artefacts=$1
out=$2
here=$(cd "$(dirname "$0")/.." && pwd)
version=$(sed -nE 's/^project \(PLLGlitch VERSION ([0-9.]+).*/\1/p' "$here/CMakeLists.txt")
[ -n "$version" ] || { echo "no version in CMakeLists.txt" >&2; exit 1; }

work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
mkdir -p "$out" "$work/root/Library/Audio/Plug-Ins/VST3"
ditto "$artefacts/VST3/PLL Glitch.vst3" "$work/root/Library/Audio/Plug-Ins/VST3/PLL Glitch.vst3"

plugin="$work/root/Library/Audio/Plug-Ins/VST3/PLL Glitch.vst3"
if [ -n "${APP_IDENTITY:-}" ]; then
    codesign --force --deep --options runtime --timestamp --sign "$APP_IDENTITY" "$plugin"
else
    codesign --force --deep --sign - "$plugin"
fi

# Relocation would let the installer "update" a stray copy elsewhere instead of the plug-in folder.
pkgbuild --analyze --root "$work/root" "$work/components.plist" >/dev/null
# macOS lists the bundle here only if it treats .vst3 as a component; if it does not, nothing can be relocated.
if /usr/libexec/PlistBuddy -c "Print :0:RootRelativeBundlePath" "$work/components.plist" >/dev/null 2>&1; then
    /usr/libexec/PlistBuddy -c "Set :0:BundleIsRelocatable false" "$work/components.plist" 2>/dev/null \
        || /usr/libexec/PlistBuddy -c "Add :0:BundleIsRelocatable bool false" "$work/components.plist"
fi

pkg="$out/PLL-Glitch-$version-macOS-universal.pkg"
pkgbuild --root "$work/root" --component-plist "$work/components.plist" --identifier com.vfxchris581.pllglitch.vst3 \
         --version "$version" --install-location / "$work/plugin.pkg"
cat > "$work/distribution.xml" <<XML
<?xml version="1.0" encoding="utf-8"?>
<installer-gui-script minSpecVersion="2">
    <title>PLL Glitch $version</title>
    <options customize="never" hostArchitectures="x86_64,arm64" rootVolumeOnly="true"/>
    <volume-check><allowed-os-versions><os-version min="10.13"/></allowed-os-versions></volume-check>
    <choices-outline><line choice="default"/></choices-outline>
    <choice id="default" title="PLL Glitch VST3"><pkg-ref id="com.vfxchris581.pllglitch.vst3"/></choice>
    <pkg-ref id="com.vfxchris581.pllglitch.vst3" version="$version">plugin.pkg</pkg-ref>
</installer-gui-script>
XML
sign=()
[ -n "${INSTALLER_IDENTITY:-}" ] && sign=(--sign "$INSTALLER_IDENTITY" --timestamp)
productbuild --distribution "$work/distribution.xml" --package-path "$work" ${sign[@]+"${sign[@]}"} "$pkg"

if [ -n "${NOTARY_PROFILE:-}" ]; then
    xcrun notarytool submit "$pkg" --keychain-profile "$NOTARY_PROFILE" --wait
    xcrun stapler staple "$pkg"
fi
echo "$pkg"
