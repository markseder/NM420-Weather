# Prototype photos · Фотографии прототипа

[English](../README.md) · [Русский](../README.ru.md)

| NM-EPD-420 v1.0 | Unpopulated LoRa position · Площадка без модуля LoRa |
|:--|:--|
| ![Board](board.jpg) | ![DIO1 IO14 and IO47](pads.jpg) |

The three buttons at the top are BOOT, USER and RESET, left to right. Look for **DIO1 / IO14** on the empty LoRa footprint. GPIO47 is the power enable signal. Do not use it as a supply pin.

Сверху слева направо расположены BOOT, USER и RESET. На свободной площадке LoRa найдите **DIO1 / IO14**. GPIO47 управляет включением питания. Питать от него датчик напрямую нельзя.

## DHT22 · Ra-02

![2 GND, 3 +3.3 V, 6 DATA GPIO14](dht22-wiring.jpg)

Count from the top of the left row, including unused pads. Считайте сверху вниз по левому ряду, включая незадействованные контакты. [Ra-02 pinout / Распиновка, p. 10](https://make.net.za/wp-content/datasheets/Ai-Thinker%20Ra-02%20Datasheet%20v1%20-%20English.pdf#page=10).

| DHT22 module · Модуль DHT22 | 603040 · 3.7 V · 700 mAh |
|:--|:--|
| ![DHT22](dht22.jpg) | ![Battery and DHT22](battery.jpg) |

| Sensor label · Маркировка | Connection · Подключение |
|---|---|
| − | GND |
| OUT | GPIO14 |
| + | 3.3 V |

Check the labels on your particular module. The photo shows the back of a three-pin breakout. A bare four-pin sensor has a different pinout. Keep the outdoor sensor away from the window frame, rain and direct sunlight.

Проверьте маркировку своего модуля. На фото видна обратная сторона трёхконтактной платы. У датчика без платы четыре вывода и другая распиновка. Выносной датчик разместите вдали от оконной рамы, защитите от осадков и прямого солнца.
