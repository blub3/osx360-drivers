#!/bin/bash
# padview-bundle.sh BINARY DIR: makes DIR/padview.app around the padview binary (no nib, no resources), for `open`.
# padview then reads its arguments from DIR/padview.args (one per line). Runs on the G5 and on the Xbox (bash 2.05).
set -e
bin=$1; dir=$2
[ -f "$bin" ] && [ -d "$dir" ] || { echo "usage: padview-bundle.sh BINARY DIR" >&2; exit 64; }
rm -rf "$dir/padview.app"
mkdir -p "$dir/padview.app/Contents/MacOS"
cp "$bin" "$dir/padview.app/Contents/MacOS/padview"
chmod 755 "$dir/padview.app/Contents/MacOS/padview"
cat > "$dir/padview.app/Contents/Info.plist" <<'PLIST'
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0">
<dict>
  <key>CFBundleExecutable</key><string>padview</string>
  <key>CFBundleIdentifier</key><string>org.osx360.padview</string>
  <key>CFBundleName</key><string>padview</string>
  <key>CFBundlePackageType</key><string>APPL</string>
  <key>CFBundleInfoDictionaryVersion</key><string>6.0</string>
  <key>CFBundleVersion</key><string>1</string>
  <key>NSPrincipalClass</key><string>NSApplication</string>
</dict>
</plist>
PLIST
echo "bundle: $dir/padview.app"
