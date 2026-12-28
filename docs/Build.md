# Arduino IDE · Сборка

[English](../README.md) · [Русский](../README.ru.md)

1. Install **esp32 by Espressif Systems 3.2.1**. Extract [Arduino-libraries.zip](../dependencies/Arduino-libraries.zip) into the sketchbook libraries directory. Each library should have its own folder directly under libraries. Avoid duplicate versions.
2. Open [NM420_Weather_25.ino](../NM420_Weather_25/NM420_Weather_25.ino). Keep all adjacent files including partitions.csv.
3. Select **LilyGo T-Display-S3** as the build profile, USB CDC On Boot **Enabled**, Erase All Flash Before Sketch Upload **Disabled**. Verify and upload. Back up the board before changing its partition layout.

1. Установите **esp32 by Espressif Systems 3.2.1**. Распакуйте [библиотеки](../dependencies/Arduino-libraries.zip) в каталог libraries папки скетчей. Сразу в нём должны лежать шесть папок библиотек. Избегайте дублирования версий.
2. Откройте [NM420_Weather_25.ino](../NM420_Weather_25/NM420_Weather_25.ino). Оставьте рядом все файлы скетча, включая partitions.csv.
3. Выберите профиль **LilyGo T-Display-S3**, USB CDC On Boot **Enabled**, Erase All Flash Before Sketch Upload **Disabled**. Выполните проверку и загрузку. Перед изменением разметки памяти сохраните резервную копию.

Arduino CLI 1.2.2 · esp32:esp32:lilygo_t_display_s3:CDCOnBoot=cdc

| Library | Version |
|---|---|
| Adafruit BusIO | 1.17.0 |
| Adafruit GFX Library | 1.11.11 |
| Adafruit Unified Sensor | 1.1.15 |
| ArduinoJson | 7.3.1 |
| DHT sensor library | 1.4.6 |
| GxEPD2 | 1.6.8 |

## Credits · Авторы и лицензии

- Forecast / Прогноз — [Open-Meteo](https://open-meteo.com/) · [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/).
- Display support adapted from / Драйверы экрана на основе [RockBase-lab/ESP32-Dashboard](https://github.com/RockBase-lab/ESP32-Dashboard) · [MIT notice](../notices/Rockbase-LICENSE).
- [GxEPD2](https://github.com/ZinggJM/GxEPD2) · [GPLv3](../notices/GxEPD2-GPLv3.txt). Library sources and notices are in the dependency archive. Исходники и лицензии библиотек находятся в архиве зависимостей.
- DejaVu Sans · [Font notices](../notices/Font-LICENSE).
