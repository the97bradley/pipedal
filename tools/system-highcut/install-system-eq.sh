#!/bin/bash
# Install a system-wide 1 kHz capture high-cut for PiPedal (all presets).
# Run on the Raspberry Pi:  sudo bash install-system-eq.sh
set -euo pipefail

ROOT="$(cd "$(dirname "$0")" && pwd)"
LIB_DST=/usr/local/lib/libpipedal_capture_lpf.so
DROP_IN=/etc/systemd/system/pipedald.service.d/system-eq.conf
CUTOFF="${PIPEDAL_HICUT_HZ:-1000}"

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
Environment=PIPEDAL_HICUT_HZ=$CUTOFF
EOF

systemctl daemon-reload
systemctl restart pipedald
echo "System high-cut enabled: ${CUTOFF} Hz 4th-order LPF on all PiPedal capture."
echo "Applies to every preset. To disable: sudo rm $DROP_IN && sudo systemctl daemon-reload && sudo systemctl restart pipedald"
