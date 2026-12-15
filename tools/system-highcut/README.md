# System-wide capture high-cut

Kills the high EMI whistle on the bass input **before** any pedalboard, so it is not per-preset.

A 4th-order Butterworth low-pass (default **1000 Hz**) is applied to every ALSA capture buffer PiPedal reads.

## Install on the Pi

```bash
cd tools/system-highcut
make test
sudo bash install-system-eq.sh
```

Optional cutoff:

```bash
sudo PIPEDAL_HICUT_HZ=1200 bash install-system-eq.sh
```

`0` disables the filter.

## Uninstall

```bash
sudo rm /etc/systemd/system/pipedald.service.d/system-eq.conf
sudo systemctl daemon-reload
sudo systemctl restart pipedald
```
