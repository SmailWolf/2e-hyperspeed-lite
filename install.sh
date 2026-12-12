#!/usr/bin/env bash
set -euo pipefail

DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
BIN="$DIR/build/2e-hyperspeed-lite"

INSTALL_UDEV=0
for arg in "$@"; do
    if [[ "$arg" == "--udev" ]]; then
        INSTALL_UDEV=1
    fi
done

if [[ ! -x "$BIN" ]]; then
    echo "==> Компіляція 2e-hyperspeed-lite..."
    (cd "$DIR" && qmake6 2e-hyperspeed-lite.pro -o Makefile && make -j"$(nproc)")
fi

echo "==> Встановлення бінарника та ярлика для KDE / меню програм..."
mkdir -p "$HOME/.local/bin"
mkdir -p "$HOME/.local/share/icons/hicolor/256x256/apps"
mkdir -p "$HOME/.local/share/applications"

cp -f "$BIN" "$HOME/.local/bin/2e-hyperspeed-lite"
chmod +x "$HOME/.local/bin/2e-hyperspeed-lite"
cp -f "$DIR/assets/app_icon.png" "$HOME/.local/share/icons/hicolor/256x256/apps/2e-hyperspeed-lite.png"

cat > "$HOME/.local/share/applications/2e-hyperspeed-lite.desktop" <<EOF
[Desktop Entry]
Type=Application
Name=2E Gaming HyperSpeed Lite
GenericName=Налаштування ігрової миші
Comment=Нативний Linux-конфігуратор миші 2E GAMING HYPER SPEED MOUSE LITE
Exec=$HOME/.local/bin/2e-hyperspeed-lite
Icon=2e-hyperspeed-lite
Terminal=false
Categories=Settings;HardwareSettings;Utility;
Keywords=mouse;gaming;dpi;rgb;2e;миша;
StartupWMClass=2e-hyperspeed-lite
EOF

update-desktop-database "$HOME/.local/share/applications" 2>/dev/null || true

if [[ "$INSTALL_UDEV" -eq 1 ]]; then
    echo "==> Встановлення правил udev для доступу до /dev/hidraw без sudo..."
    sudo cp -f "$DIR/udev/99-2e-hyperspeed-lite.rules" /etc/udev/rules.d/99-2e-hyperspeed-lite.rules
    sudo udevadm control --reload-rules
    sudo udevadm trigger --subsystem-match=hidraw
    echo "✓ Правила udev оновлено."
fi

echo "✓ Встановлено! Тепер програму можна запускати з меню програм («2E Gaming HyperSpeed Lite») або командою: 2e-hyperspeed-lite"
