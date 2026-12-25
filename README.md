# NanoVNA-H4 WiFi Bridge

Firmware for a Seeed XIAO ESP32-C6 that connects to the UART of a NanoVNA-H4 and serves live S11 measurements to a browser. No app or PC software needed.

![Bridge in its case on the back of a NanoVNA-H4, connected by three wires](resources/Finished%20installation.png)

- SWR and Smith charts, with impedance at the best match and at a marker
- SWR ≤ 2 band edges and bandwidth
- Presets from 80 m to 70 cm, or a custom range from 10 kHz to 1.5 GHz
- Reference trace for before/after comparison
- NanoVNA battery, firmware and calibration status
- UART terminal view with log export

```
Browser <--WiFi/HTTP--> XIAO ESP32-C6 <--UART 115200 8N1--> NanoVNA-H4
```

## Requirements

- NanoVNA-H4 with one of:
  - DipStick DT-2.01 or later, built with the serial port enabled (`make TARGET=F303 PCLINK=1`, from the `h4-pclink` branch)
  - [DiSlord firmware](https://github.com/DiSlord/NanoVNA-D) with the `CONFIG > CONNECTION` menu
- Seeed XIAO ESP32-C6 and a USB-C data cable
- 3-pin 2.54 mm header, three thin wires and a soldering iron
- Arduino IDE 2.x or `arduino-cli`, with the `esp32` core by Espressif, version 3.x (builds with 3.3.12)

No extra Arduino libraries are needed.

## 1. Software installation

### Configure

The folder must be named `nanovna_bridge`, same as the `.ino` file.

```bash
cd nanovna_bridge
cp config.example.h config.h
```

Edit `config.h`:

| Setting | Meaning |
|---|---|
| `WIFI_SSID`, `WIFI_PASS` | Your network (2.4 GHz only) |
| `AP_SSID`, `AP_PASS` | Fallback access point; the password needs at least 8 characters |
| `HOSTNAME` | mDNS name: `nanovna` gives `http://nanovna.local` |
| `RX_PIN`, `TX_PIN` | UART pins on the XIAO |
| `BAUD` | Default UART speed. You can change it later on the status page |

`config.h` is in `.gitignore` because it holds your WiFi password.

### Build and upload: arduino-cli

```bash
URL=https://espressif.github.io/arduino-esp32/package_esp32_index.json
arduino-cli core update-index --additional-urls "$URL"
arduino-cli core install esp32:esp32 --additional-urls "$URL"

arduino-cli compile --fqbn esp32:esp32:XIAO_ESP32C6 .
arduino-cli board list                      # find the port
arduino-cli upload --fqbn esp32:esp32:XIAO_ESP32C6 -p /dev/ttyACM0 .
arduino-cli monitor -p /dev/ttyACM0 -c baudrate=115200
```

### Back up and restore

Set these first, with your own port:

```bash
FQBN=esp32:esp32:XIAO_ESP32C6
PORT=/dev/ttyACM0
```

**Keep a build.** This saves the compiled firmware, so you can go back to it later without the source or a rebuild:

```bash
arduino-cli compile --fqbn $FQBN --output-dir backup/build .                 # back up
arduino-cli upload --fqbn $FQBN -p $PORT --input-dir backup/build .          # restore
```

**Copy the whole flash.** This saves whatever is on the XIAO now, including saved settings, even if you don't have its source. `arduino-cli` can't read flash, so this uses the `esptool` (v5) that comes with the `esp32` core:

```bash
ESPTOOL=$(find "$(arduino-cli config get directories.data)/packages/esp32/tools/esptool_py" \
  -type f -name esptool | sort -V | tail -1)

# back up all 4 MB
mkdir -p backup
"$ESPTOOL" --chip esp32c6 --port $PORT read-flash 0 0x400000 backup/xiao-$(date +%F).bin

# restore: overwrites the whole flash
"$ESPTOOL" --chip esp32c6 --port $PORT write-flash 0 backup/xiao-2026-12-25.bin
```

Close the serial monitor first. Both commands restart the XIAO.

Backups contain your WiFi password in plain text. `.gitignore` excludes these files; don't share them.

### Build and upload: Arduino IDE

1. In `File > Preferences`, add this to the additional boards manager URLs:
   `https://espressif.github.io/arduino-esp32/package_esp32_index.json`
2. In `Boards Manager`, install **esp32 by Espressif Systems**, 3.x.
3. Open `nanovna_bridge.ino`, select the **XIAO_ESP32C6** board and its port.
4. Upload, then open the Serial Monitor at 115200.

On Linux, a "permission denied" error on the port means your user is not in the `dialout` group:

```bash
sudo usermod -aG dialout "$USER"            # then log out and back in
```

If the upload can't connect, hold **BOOT** on the XIAO while plugging in USB, then retry.

### Check WiFi

The serial monitor prints the address when the bridge connects, and every 30 s after that:

```
Connected to: MyNetwork
IP:  192.168.1.50
URL: http://192.168.1.50  or  http://nanovna.local
```

After three failed attempts the bridge starts its own access point (`AP_SSID`) and prints the reason and the address to use.

## 2. Hardware UART setup

### Wiring

Turn the H4 off and unplug both USB cables before opening the case. Disconnect the battery before soldering.

The UART is on pad group **P3**, next to the USB-C connector. On board v4.3 the pads are, from the battery side towards USB-C: `VCC`, `VDD`, `PA4`, `UART_TX`, `UART_RX`, `GND`. Solder a 3-pin header to the last three:

![NanoVNA-H4 board v4.3 with a 3-pin header on the UART_TX, UART_RX and GND pads of P3](resources/NanoVNA%20with%20UART%20header%20installed.png)

TX and RX are crossed:

| NanoVNA-H4 | XIAO ESP32-C6 | Direction |
|---|---|---|
| `UART_TX` | `D7` (GPIO17, RX) | H4 → bridge |
| `UART_RX` | `D6` (GPIO16, TX) | bridge → H4 |
| `GND` | `GND` | common ground |

- On other board revisions the position and order may differ: follow the silkscreen labels.
- Check the ground pad for continuity with an SMA connector shell.
- Both sides use 3.3 V logic, so no level shifter is needed. Do not connect a 5 V or RS-232 adapter: the ESP32-C6 pins are not 5 V tolerant.
- Keep the wires short and away from the RF section.

### Power

Power the XIAO from its own USB-C port (charger or power bank). Leave the `VCC` and `VDD` pads on P3 unconnected: their voltage and current ratings are not documented here, and the ESP32-C6 draws high current peaks when WiFi transmits.

### NanoVNA settings: DipStick

In `Settings` on the H4:

1. **Serial speed**: press until it shows **115200** (the default is 38400).
2. **PC link**: press until it shows **Serial port**.

Both are saved as you change them. If your build has no **Serial speed** row, set the speed over USB before changing **PC link**. Open the H4's USB serial port in a terminal and send:

```
usart_cfg 115200
saveconfig
```

While **PC link** is on **Serial port**, USB programs such as NanoVNA-Saver get no answer. Set it back to **USB** to use them.

### NanoVNA settings: DipStick Lite (2.8" NanoVNA-H)

Lite has a **PC link** row but no speed row, and its default speed is 38400. Set **PC link** to **serial port**, then pick 38400 on the bridge (see below). To use another speed, send the `usart_cfg` and `saveconfig` commands above over USB first.

### NanoVNA settings: DiSlord firmware

On the H4 screen:

1. `CONFIG > CONNECTION > SERIAL SPEED`: select **115200** (the firmware default is 38400).
2. `CONFIG > CONNECTION > CONNECTION`: tap until it shows **SERIAL**.
3. `CONFIG > SAVE CONFIG`, so the settings survive a power cycle.

In SERIAL mode the H4 no longer answers commands over USB. To use NanoVNA-Saver or similar over USB, switch `CONNECTION` back to **USB**.

### UART speed on the bridge

Tap the battery bar and choose **UART speed**. It must match the speed set on the NanoVNA. The change takes effect at once and is kept after a restart.

## 3. Usage

1. Calibrate the H4 for the range you want to measure. The bridge does not calibrate: it uses the calibration currently loaded on the H4. DipStick loads one per band, so select the same band on the H4 as in the browser.
2. Power on the H4 and the bridge.
3. Open `http://nanovna.local`, or the IP address if mDNS doesn't work on your device.
4. Pick a band, or enter a range in MHz and press **Set**.

Tap the SWR chart to place a marker. **Ref** freezes the current trace for comparison; press it again to remove it. Tap the battery bar for the status page.

## HTTP API

| Request | Result |
|---|---|
| `GET /data` | Last sweep as JSON: `seq`, `start`, `stop`, `s11` as `[re, im]` pairs |
| `GET /status` | H4 and bridge status as JSON; `?refresh=1` asks the H4 again |
| `GET /log?since=<pos>` | UART traffic after `pos`; the next position is in the `X-Pos` header |
| `POST /set` | Form fields `start`, `stop` (Hz) and `n` (11 to 201 points) |
| `POST /baud` | Form field `baud` (9600 to 3000000); saved on the bridge |

```bash
curl -d 'start=14000000&stop=14350000&n=101' http://nanovna.local/set
curl http://nanovna.local/data
```

There is no authentication or TLS. Use it on a trusted network and don't expose it to the internet.

## Troubleshooting

| Symptom | Check |
|---|---|
| Page stays on `waiting for NanoVNA...` | H4 on and set to its serial port (`PC link` or `CONNECTION`), same UART speed on both sides, TX/RX crossed, common ground |
| `## timeout: check wiring...` in the terminal | Same as above; the terminal shows only `>>` lines when nothing comes back |
| Only dots or garbage in the terminal | UART speed differs: try the others on the status page. If none works, check that `D7` is on the TX pad and that GND is connected |
| `## incomplete sweep` | Loose or long wires, poor ground |
| Works until the H4 is restarted | `SAVE CONFIG` (or `saveconfig`) was skipped |
| `STALE: no new sweeps` | H4 turned off, or a wire came loose |
| `bridge unreachable` | XIAO power and WiFi; look for the fallback access point |
| `nanovna.local` not found | Use the IP address from the serial monitor or router |

## License

Copyright (C) 2026 YO3EDC

Licensed under the GNU General Public License, version 3. See [LICENSE](LICENSE). This program comes with ABSOLUTELY NO WARRANTY.
