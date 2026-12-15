#!/bin/bash
# Install a system-wide capture notch for the EMI whistle (all presets).
# Run on the Raspberry Pi:  sudo bash install-system-eq.sh
set -euo pipefail

ROOT="$(cd "$(dirname "$0")" && pwd)"
LIB_DST=/usr/local/lib/libpipedal_capture_lpf.so
DROP_IN=/etc/systemd/system/pipedald.service.d/system-eq.conf
NOTCH_HZ="${PIPEDAL_NOTCH_HZ:-2000}"
NOTCH_Q="${PIPEDAL_NOTCH_Q:-5}"

if [[ "$(id -u)" -ne 0 ]]; then
  echo "Run as root: sudo bash $0" >&2
  exit 1
fi

if [[ ! -f "$ROOT/libpipedal_capture_lpf.so" ]]; then
  echo "Building libpipedal_capture_lpf.so"
  make -C "$ROOT" libpipedal_capture_lpf.so
fi

install -m 0755 "$ROOT/libpipedal_capture_lpf.so" "$LIB_DST"
mkdir -p /etc/systemd/system/pipedald.service.d
cat > "$DROP_IN" <<EOF
[Service]
Environment=LD_PRELOAD=$LIB_DST
Environment=PIPEDAL_NOTCH_HZ=$NOTCH_HZ
Environment=PIPEDAL_NOTCH_Q=$NOTCH_Q
Environment=PIPEDAL_EQ_FLAG=/run/pipedal-eq/flag
RuntimeDirectory=pipedal-eq
RuntimeDirectoryMode=0777
EOF
mkdir -p /run/pipedal-eq
echo on > /run/pipedal-eq/flag
chmod 666 /run/pipedal-eq/flag
rm -f /etc/systemd/system/pipedald.service.d/system-eq.conf.off

systemctl daemon-reload
systemctl restart pipedald
echo "System notch enabled: ${NOTCH_HZ} Hz + $((NOTCH_HZ * 2)) Hz  Q=${NOTCH_Q}  on all PiPedal capture."
echo "Applies to every preset. To disable: sudo rm $DROP_IN && sudo systemctl daemon-reload && sudo systemctl restart pipedald"
