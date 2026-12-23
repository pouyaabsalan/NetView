#!/usr/bin/env bash
set -euo pipefail
ROOT_DIR="$(cd "$(dirname "$0")/../.." && pwd)"
OUT_DIR="${1:-$ROOT_DIR/dist/linux}"
mkdir -p "$OUT_DIR"

echo "Building NetView V 0.0.6 for Linux (x64)..."
g++ -std=c++20 -O2 -s -Wall -Wextra \
  "$ROOT_DIR/src/linux/linux_main.cpp" \
  "$ROOT_DIR/src/linux/linux_sys.cpp" \
  "$ROOT_DIR/src/shared/netview_store.cpp" \
  "$ROOT_DIR/src/shared/netview_ui.cpp" \
  -o "$OUT_DIR/netview" \
  $(pkg-config --cflags --libs gtk+-3.0 libcurl) -lpthread

# Extract 256x256 PNG icon from netview.ico using Python/Pillow if present or fallback
python3 - <<PYEOF
import pathlib, struct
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
    pathlib.Path("$OUT_DIR/netview.png").write_bytes(best_data)
PYEOF

# Portable tar.gz bundle
PKG_PORT="$OUT_DIR/portable_tmp/NetView-V0.0.6-linux-x64"
mkdir -p "$PKG_PORT"
cp "$OUT_DIR/netview" "$PKG_PORT/netview"
chmod +x "$PKG_PORT/netview"
[ -f "$OUT_DIR/netview.png" ] && cp "$OUT_DIR/netview.png" "$PKG_PORT/netview.png"
cat > "$PKG_PORT/install.sh" << 'EOF'
#!/usr/bin/env bash
set -e
DIR="$(cd "$(dirname "$0")" && pwd)"
mkdir -p "$HOME/.local/bin" "$HOME/.local/share/applications" "$HOME/.local/share/icons/hicolor/256x256/apps"
cp "$DIR/netview" "$HOME/.local/bin/netview"
chmod +x "$HOME/.local/bin/netview"
[ -f "$DIR/netview.png" ] && cp "$DIR/netview.png" "$HOME/.local/share/icons/hicolor/256x256/apps/netview.png"
cat > "$HOME/.local/share/applications/netview.desktop" << EOD
[Desktop Entry]
Type=Application
Name=NetView
Comment=Lightweight Network Monitor
Exec=$HOME/.local/bin/netview
Icon=netview
Terminal=false
Categories=Network;Monitor;Utility;
EOD
echo "NetView installed to ~/.local/bin/netview"
EOF
chmod +x "$PKG_PORT/install.sh"
tar -C "$OUT_DIR/portable_tmp" -czf "$OUT_DIR/NetView-V0.0.6-linux-x64.tar.gz" "NetView-V0.0.6-linux-x64"
rm -rf "$OUT_DIR/portable_tmp"

# Debian .deb package
DEB_ROOT="$OUT_DIR/deb_root"
mkdir -p "$DEB_ROOT/DEBIAN" "$DEB_ROOT/usr/bin" "$DEB_ROOT/usr/share/applications" "$DEB_ROOT/usr/share/icons/hicolor/256x256/apps"
cp "$OUT_DIR/netview" "$DEB_ROOT/usr/bin/netview"
chmod 0755 "$DEB_ROOT/usr/bin/netview"
[ -f "$OUT_DIR/netview.png" ] && cp "$OUT_DIR/netview.png" "$DEB_ROOT/usr/share/icons/hicolor/256x256/apps/netview.png"
cat > "$DEB_ROOT/usr/share/applications/netview.desktop" << 'EOF'
[Desktop Entry]
Type=Application
Name=NetView
Comment=Lightweight Network Monitor & Bandwidth Manager
Exec=/usr/bin/netview
Icon=netview
Terminal=false
Categories=Network;Monitor;Utility;
EOF
cat > "$DEB_ROOT/DEBIAN/control" << 'EOF'
Package: netview
Version: 0.0.6
Section: net
Priority: optional
Architecture: amd64
Maintainer: PouyaDev (Pouya Absalan) <https://t.me/pouyaabsalandev>
Depends: libc6, libstdc++6, libgtk-3-0 | libgtk-3-0t64, libcairo2, libpango-1.0-0, libpangocairo-1.0-0, libcurl4 | libcurl4t64, iputils-ping
Description: Lightweight Linux Network Monitor & Bandwidth Manager
 Real-time speeds, per-app attribution, watchlist, multi-IP ping monitor,
 taskbar ping slider, Local/Public IP display, and 6-language support.
EOF
dpkg-deb --build --root-owner-group "$DEB_ROOT" "$OUT_DIR/NetView-V0.0.6-linux-amd64.deb"
rm -rf "$DEB_ROOT"
ls -lh "$OUT_DIR"
