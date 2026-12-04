#!/bin/bash
# usage: make_mac_pkg.sh <DtBlkFix.vst3> <version> <out.pkg>
# an installer that puts the plugin in ~/Library/Audio/Plug-Ins/VST3 (no admin password)
set -euo pipefail

vst3=$1
version=$2
out=$3

work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT

mkdir -p "$work/root"
ditto "$vst3" "$work/root/DtBlkFix.vst3"

pkgbuild --analyze --root "$work/root" "$work/component.plist"
plutil -replace 0.BundleIsRelocatable -bool NO "$work/component.plist"
plutil -replace 0.BundleOverwriteAction -string upgrade "$work/component.plist"

pkgbuild --root "$work/root" --component-plist "$work/component.plist" \
  --identifier com.kadspace.dtblkfix.vst3 --version "$version" \
  --install-location /Library/Audio/Plug-Ins/VST3 "$work/DtBlkFix-vst3.pkg"

cat > "$work/distribution.xml" <<EOF
<?xml version="1.0" encoding="utf-8"?>
<installer-gui-script minSpecVersion="2">
    <title>DtBlkFix $version</title>
    <domains enable_anywhere="false" enable_currentUserHome="true" enable_localSystem="false"/>
    <options customize="never" require-scripts="false" hostArchitectures="arm64"/>
    <volume-check>
        <allowed-os-versions><os-version min="11.0"/></allowed-os-versions>
    </volume-check>
    <choices-outline><line choice="vst3"/></choices-outline>
    <choice id="vst3" title="DtBlkFix VST3"><pkg-ref id="com.kadspace.dtblkfix.vst3"/></choice>
    <pkg-ref id="com.kadspace.dtblkfix.vst3" version="$version">DtBlkFix-vst3.pkg</pkg-ref>
</installer-gui-script>
EOF

productbuild --distribution "$work/distribution.xml" --package-path "$work" "$out"
