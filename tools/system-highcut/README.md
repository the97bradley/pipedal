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
eq                # toggle
eq on
eq off
eq status
eq unload         # fully remove the filter (restarts audio)
eq load           # put it back
```

`on`/`off` take effect within about 20 ms and do not restart `pipedald`.
`unload`/`load` restart audio and are the true A/B of the whole capture filter.

## Uninstall

```bash
sudo rm /etc/systemd/system/pipedald.service.d/system-eq.conf
sudo systemctl daemon-reload
sudo systemctl restart pipedald
```
