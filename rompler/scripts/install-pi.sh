#!/usr/bin/env bash
# Install a built ProgRompler on a Raspberry Pi (or any Linux box) and start it at boot.
#   scripts/install-pi.sh [build-dir]        (run as your normal user; it uses sudo)
# Puts the app and data in /opt/progrompler, and enables the systemd service in deploy/progrompler.service.
# Copy the sf2_sfz and sf2_wav folders to /opt/progrompler/samples/ yourself (they are large).
set -euo pipefail
cd "$(dirname "$0")/.."
BUILD_DIR="${1:-build-linux}"
APP="$BUILD_DIR/ProgRompler_artefacts/ProgRompler"
[ -x "$APP" ] || APP="$BUILD_DIR/ProgRompler_artefacts/Release/ProgRompler"
[ -x "$APP" ] || { echo "No built app in $BUILD_DIR - run scripts/build-linux.sh first"; exit 1; }

sudo mkdir -p /opt/progrompler/samples
sudo install -m 755 "$APP" /opt/progrompler/ProgRompler
sudo rm -rf /opt/progrompler/data && sudo cp -r data /opt/progrompler/data
sed "s/@USER@/$(id -un)/" deploy/progrompler.service | sudo tee /etc/systemd/system/progrompler.service >/dev/null
sudo systemctl daemon-reload
sudo systemctl enable progrompler.service
echo "Installed. Samples go in /opt/progrompler/samples/{sf2_sfz,sf2_wav}."
echo "Start now: sudo systemctl start progrompler    Logs: journalctl -u progrompler -f"
