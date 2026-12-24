# arduino_random

Prints a pseudo-random number from 0 to 999 every second. The generator is
seeded once with `randomSeed(analogRead(WB_A0))`; on the RAK19007, A0 also
reads the battery voltage divider.

## Hardware

RAK4631 on a RAK19007 base board, connected over USB. No wiring.

## Build

Select the RAK19007 base board (Tools > RAKwireless WisBlock Base > RAK19007), or
with arduino-cli:

```shell
arduino-cli compile -b rak:zephyr:rak4631 --board-options rak_baseboard=rak19007 sketch/arduino_random
```
