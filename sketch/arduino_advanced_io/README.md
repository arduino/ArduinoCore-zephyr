# arduino_advanced_io

Measures how long the WB_IO1 pin is held LOW with `pulseIn()` and drives the
blue LED with `tone()`, depending on the pulse length:

| LOW pulse     | Blue LED                             |
|---------------|--------------------------------------|
| under 5 s     | unchanged                            |
| 5 s to 10 s   | on (494 Hz `tone()`, looks steady)   |
| 10 s to 15 s  | on for 5 s                           |
| 15 s and more | off                                  |

`pulseIn()` gives up 20 s after it starts waiting and returns 0, so press and
release the button within that time.

## Hardware

- RAK4631 on a RAK19007 base board, connected over USB.
- A push button between IO1 and GND. IO1 uses the internal pull-up, so no
  resistor is needed.

## Build

Select the RAK19007 base board (Tools > RAKwireless WisBlock Base > RAK19007), or
with arduino-cli:

```shell
arduino-cli compile -b rak:zephyr:rak4631 --board-options rak_baseboard=rak19007 sketch/arduino_advanced_io
```
