#!/usr/bin/env bash
set -euo pipefail
ROOT_DIR="$(cd "$(dirname "$0")/../.." && pwd)"
OUT_DIR="${1:-$ROOT_DIR/dist/macos}"
mkdir -p "$OUT_DIR"

echo "Building NetView V 0.0.6 for macOS (Universal arm64 + x86_64)..."
APP_DIR="$OUT_DIR/NetView.app"
rm -rf "$APP_DIR"
mkdir -p "$APP_DIR/Contents/MacOS" "$APP_DIR/Contents/Resources"

clang++ -std=c++20 -O2 -Wall -Wextra -fobjc-arc -arch arm64 -arch x86_64 \
  "$ROOT_DIR/src/macos/mac_main.mm" \
  "$ROOT_DIR/src/macos/mac_sys.mm" \
  "$ROOT_DIR/src/shared/netview_store.cpp" \
  "$ROOT_DIR/src/shared/netview_ui.cpp" \
  -o "$APP_DIR/Contents/MacOS/NetView" \
  -framework Cocoa -framework CoreGraphics -framework CoreText -framework QuartzCore

# Build NetView.icns from netview.ico's embedded 256x256 PNG
python3 - <<PYEOF
import pathlib, struct, subprocess
ico = pathlib.Path("$ROOT_DIR/src/netview.ico").read_bytes()
cnt = struct.unpack_from("<H", ico, 4)[0]
best_data = b""
best_w = 0
for i in range(cnt):
    w, h, _, _, _, _, sz, off = struct.unpack_from("<BBBBHHII", ico, 6 + i * 16)
    rw = 256 if w == 0 else w
    chunk = ico[off:off+sz]
    if chunk.startswith(b"\x89PNG") and rw >= best_w:
        best_w = rw
        best_data = chunk
if best_data:
    iconset = pathlib.Path("$OUT_DIR/NetView.iconset")
    iconset.mkdir(exist_ok=True)
    base_png = pathlib.Path("$OUT_DIR/icon_base.png")
    base_png.write_bytes(best_data)
    for sz, name in [(16,"icon_16x16.png"),(32,"icon_16x16@2x.png"),(32,"icon_32x32.png"),(64,"icon_32x32@2x.png"),
                     (128,"icon_128x128.png"),(256,"icon_128x128@2x.png"),(256,"icon_256x256.png")]:
        subprocess.run(["sips", "-z", str(sz), str(sz), str(base_png), "--out", str(iconset / name)], check=True, stdout=subprocess.DEVNULL)
    subprocess.run(["iconutil", "-c", "icns", str(iconset), "-o", "$APP_DIR/Contents/Resources/NetView.icns"], check=True)
PYEOF
rm -rf "$OUT_DIR/NetView.iconset" "$OUT_DIR/icon_base.png"

cat > "$APP_DIR/Contents/Info.plist" << 'EOF'
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0">
<dict>
  <key>CFBundleName</key><string>NetView</string>
  <key>CFBundleDisplayName</key><string>NetView</string>
  <key>CFBundleIdentifier</key><string>dev.pouya.netview</string>
  <key>CFBundleVersion</key><string>0.0.6</string>
  <key>CFBundleShortVersionString</key><string>0.0.6</string>
  <key>CFBundleExecutable</key><string>NetView</string>
  <key>CFBundleIconFile</key><string>NetView</string>
  <key>CFBundlePackageType</key><string>APPL</string>
  <key>NSHighResolutionCapable</key><true/>
  <key>LSMinimumSystemVersion</key><string>12.0</string>
</dict>
</plist>
EOF

ditto -c -k --keepParent "$APP_DIR" "$OUT_DIR/NetView-V0.0.6-macOS-universal.zip"

DMG_STAGE="$OUT_DIR/dmg_stage"
rm -rf "$DMG_STAGE"
mkdir -p "$DMG_STAGE"
cp -R "$APP_DIR" "$DMG_STAGE/"
ln -s /Applications "$DMG_STAGE/Applications"
hdiutil create -volname "NetView V 0.0.6" -srcfolder "$DMG_STAGE" -ov -format UDZO "$OUT_DIR/NetView-V0.0.6-macOS-universal.dmg"
rm -rf "$DMG_STAGE"
ls -lh "$OUT_DIR"
