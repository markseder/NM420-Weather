# NM420 Weather · 2.5 ECO

**English** · [Русский](README.ru.md) · [Download ZIP](https://github.com/markseder/NM420-Weather/archive/refs/heads/main.zip)

<img src="docs/station.jpg" width="520" alt="Working NM420 station in Magadan, 24.4 °C inside and −19.8 °C outside">

A battery-powered weather station for the **NM-EPD-420 without LoRa**. Read indoor and outdoor temperatures and humidity alongside a three-day [Open-Meteo](https://open-meteo.com/) forecast. One firmware supports English and Russian. Select English in the local web panel.

![Weather, 24-hour charts and system status in Russian and English](docs/Screens_RU_EN.png)

*Simulated readings. The lower left screen illustrates a failed forecast update.*

The station samples both sensors and refreshes the display every 15 minutes by default. It sleeps in between and connects to the router at startup and about once an hour. The footer shows when the screen was drawn. The time beside Open-Meteo shows the last successful forecast.

**Field test.** The prototype with a 700 mAh cell ran on battery for nearly a week with both sensors and online forecasts working. Total runtime to depletion is unknown. Runtime depends on the cell, Wi-Fi reception and refresh interval. The battery icon estimates charge from voltage and can be misleading on USB.

## Hardware

| Part | Connection |
|---|---|
| NM-EPD-420 v1.0, ESP32-S3 | 16 MB flash, 8 MB OPI PSRAM, 4.2″ 400 × 300 tri-colour e-paper. Tested with SSD1619A |
| Onboard AHT20 | SDA GPIO39, SCL GPIO38, power enable GPIO40 |
| External DHT22 | DATA GPIO14, common GND, 3.3 V supply. Use a data pull-up to 3.3 V if absent from the module |
| Battery monitor | ADC GPIO3, enable GPIO43, divider ×2 |

### DHT22 wiring

![Left row of the empty Ra-02 footprint, pads 2 GND, 3 +3.3 V, 6 DATA GPIO14](docs/dht22-wiring.jpg)

Count down the **left row** from the top, including unused pads. Connect − to pad 2, + to pad 3 and OUT to pad 6 (DIO1, GPIO14).

[Board, battery and sensor photos](docs/Hardware.md)

Check the pinout before flashing. GPIO47 controls external power. GPIO14 and GPIO47 overlap with LoRa functions on other variants. Use only the matching board with flash encryption and Secure Boot disabled.

## Install on Windows

1. Extract the ZIP. Install Python 3.11 or 3.12 with the py launcher. Internet access is needed to install esptool on first use.
2. With power off, disconnect the sensor and battery. Connect a USB data cable and close serial monitors. If the port is missing, hold BOOT, tap RESET, then release BOOT.
3. **First install** — run [windows/START.cmd](windows/START.cmd), enter the COM port and choose **1**. The installer backs up and verifies all 16 MB. Allow several minutes. Check the selected mode before entering **YES**. A full install overwrites settings and may destroy existing data. A recognized Weather installation gets an app-only update. Keep backups private because they can contain passwords. Option **2** restores a backup to the same board.
4. **Repeat update only** — instead of step 3, run [windows/FAST.cmd](windows/FAST.cmd) if you have a matching verified Weather backup on this PC. Entering the COM port starts the update without another prompt. It checks the current app and partition layout, writes only the app and stops on mismatch.
5. Wait for verification. Unplug USB before reconnecting the sensor and battery. Restore power and allow the display to refresh.

## Configure from your phone

On first boot with no saved network, setup starts automatically. To reopen it, **hold BOOT for 3–4 seconds while the station sleeps**. This was tested on the board.

1. Join **NM420-Setup** using the eight digits on the display, including leading zeros. The password changes every session. Stay connected without internet.
2. Open [192.168.4.1](http://192.168.4.1). Select English, enter your 2.4 GHz Wi-Fi details, city and coordinates, then save. The city is a label. Coordinates determine the forecast and local UTC offset. Defaults are Magadan, Russia.
3. Press USER to exit setup if still open. Setup closes automatically after ten minutes. After a cold start the log waits for network time. If the password was wrong, reopen setup with BOOT.

## Daily use

| Action | Result |
|---|---|
| Tap BOOT during sleep | Weather → 24-hour charts → system → weather. Wait for sleep before the next press |
| Tap RESET | Reboot and restart min/max tracking. History stays intact. A power cycle may also restart tracking |
| Hold USER, tap RESET, release USER after two seconds | Alternate setup entry |
| Web panel → Clear history | Deletes both sensor logs and resets min/max. Export CSV first |

The charts use independent °C scales. The web panel shows interactive temperature and humidity charts, exports up to eight calendar days and accepts calibration offsets (reference minus raw reading). Offsets apply to future samples. Sampling intervals of 5, 10, 15, 30 and 60 minutes correspond to refresh intervals of 15, 20, 15, 30 and 60 minutes.

## Build and credits

[Arduino sketch, dependencies and attribution](docs/Build.md) · [Full image checksum](windows/SHA256.txt)
