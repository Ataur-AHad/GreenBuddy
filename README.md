# GreenBuddy

GreenBuddy is a small greenhouse monitor built on an STM32F103C8T6 microcontroller. It measures temperature, humidity, soil moisture and distance, shows the readings on an OLED screen, and turns on a red LED when something needs attention.

It was made as the hardware project for the CSE331 microcontroller course by Group #03.

| Everything normal | Intruder detected |
|---|---|
| ![Home screen showing GREENHOUSE SAFE](docs/images/home-safe.jpg) | ![Home screen showing ALERT INTRUDER with the red LED on](docs/images/intruder-alert.jpg) |

## Features

- Reads all sensors about every 2 seconds
- Home screen shows either "GREENHOUSE SAFE" or the most important warning
- Red LED turns on together with a warning
- Keypad menu to view each sensor on its own screen

## Hardware

- STM32F103C8T6 board with an 8 MHz crystal
- ST-Link programmer
- DHT11 temperature and humidity sensor
- Soil moisture sensor with analog output
- HC-SR04 ultrasonic distance sensor
- 128x64 SSD1306 OLED display (I2C, address `0x78` in the code, which is 7-bit `0x3C`)
- 4x4 matrix keypad
- Red LED with a resistor
- Breadboards and jumper wires

## Pin connections

![GreenBuddy pin diagram showing each part wired to the STM32 board](docs/images/pin-diagram.svg)

The diagram assumes a "Blue Pill" board. The signal pins come from the code, and the power connections are recommendations.

| Part | Signal | STM32 pin |
|---|---|---|
| OLED | SCL | PB6 |
| OLED | SDA | PB7 |
| DHT11 | Data | PB9 |
| Soil sensor | Analog out | PA7 (ADC1 channel 7) |
| HC-SR04 | Trig | PA9 |
| HC-SR04 | Echo | PA8 |
| Alert LED | Output | PA11 |
| Keypad | Rows 1 to 4 | PB12, PB13, PB14, PB15 |
| Keypad | Columns 1 to 4 | PA0, PA1, PA2, PA3 |
| ST-Link | SWDIO, SWCLK | PA13, PA14 |

All parts must share a common ground.

## How to use it

After power-on, a welcome message appears for 2 seconds and then the Home screen opens.

| Key | Action |
|---|---|
| `0` | Home |
| `#` | Menu |
| `1` | Temperature (from the menu) |
| `2` | Humidity (from the menu) |
| `3` | Soil moisture (from the menu) |
| `4` | Distance (from the menu) |
| `*` | Credits |

| Menu | Temperature |
|---|---|
| ![Menu screen](docs/images/menu.jpg) | ![Temperature screen showing 30.4 C](docs/images/temperature.jpg) |

| Humidity | Distance |
|---|---|
| ![Humidity screen showing 79.2 percent](docs/images/humidity.jpg) | ![Distance screen showing 35 cm](docs/images/distance.jpg) |

## Warnings

The Home screen shows one warning at a time. The first match in this list wins.

| Priority | Warning | Condition |
|---|---|---|
| 1 | INTRUDER | Distance below 20 cm |
| 2 | HIGH TEMP | Above 31 °C |
| 3 | LOW TEMP | Below 18 °C |
| 4 | HIGH HUMID | Above 81 % |
| 5 | LOW HUMID | Below 40 % |
| 6 | SOIL DRY | ADC reading above 4100 |
| 7 | SOIL WET | ADC reading below 1500 |

The limits are defined near the top of [`main.c`](GreenBuddy/Core/Src/main.c). A higher soil reading means drier soil.

## Build and flash

You need Keil uVision 5 with Arm Compiler 6. The last build used uVision 5.43 and compiler 6.24, with these packs:

- `Keil.STM32F1xx_DFP` 2.4.1
- `ARM.CMSIS` 6.2.0

Steps:

1. Connect all the sensors before powering the board.
2. Open `GreenBuddy/MDK-ARM/greenbuddy.uvprojx` in Keil.
3. Choose **Project > Rebuild all target files**.
4. Connect the ST-Link and choose **Flash > Download**.
5. Press reset on the board if the program does not start.

## Project structure

```
.
├── README.md
├── docs/images/            Photos used in this README
└── GreenBuddy/
    ├── greenbuddy.ioc      STM32CubeMX configuration
    ├── Core/
    │   ├── Inc/            Header files
    │   └── Src/
    │       ├── main.c      Sensors, keypad, screens and warnings
    │       ├── ssd1306.c   OLED driver
    │       └── fonts.c     OLED fonts
    ├── Drivers/            STM32 HAL and CMSIS files
    └── MDK-ARM/            Keil project
```

## Third-party code

- SSD1306 and font library by Tilen Majerle, modified by Alexander Lutsai (GNU GPL v3 or later)
- STM32 HAL drivers by STMicroelectronics and CMSIS by Arm. See the license files in `GreenBuddy/Drivers`.
