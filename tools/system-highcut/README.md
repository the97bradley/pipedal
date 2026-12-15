# System-wide capture notch

Kills the EMI whistle on the bass input **before** any pedalboard, so it is not per-preset.

Narrow notches at **2000 Hz** and **4000 Hz** (the high-B band and its harmonic). Bass fundamentals and most overtones pass.

## Install on the Pi

```bash
cd tools/system-highcut
make test
sudo bash install-system-eq.sh
```

Retune:

```bash
sudo PIPEDAL_NOTCH_HZ=2200 PIPEDAL_NOTCH_Q=6 bash install-system-eq.sh
```

`PIPEDAL_NOTCH_HZ=0` disables. Higher `PIPEDAL_NOTCH_Q` is narrower.

## A/B while playing (no restart)

```bash
~/system-highcut/eq          # toggle
~/system-highcut/eq on
~/system-highcut/eq off
~/system-highcut/eq status
```

Takes effect within about 20 ms. Does not restart `pipedald`.

## Uninstall

```bash
sudo rm /etc/systemd/system/pipedald.service.d/system-eq.conf
sudo systemctl daemon-reload
sudo systemctl restart pipedald
```
