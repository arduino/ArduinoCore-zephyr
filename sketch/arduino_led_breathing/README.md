# arduino_led_breathing

Fades the green LED in and out with `analogWrite()` (PWM, 255 steps of 10 ms
each way, about 5 s), then the blue LED, and repeats.

## Hardware

RAK4631 on a RAK19007 base board, connected over USB. No wiring.

## Build

Select the RAK19007 base board (Tools > RAKwireless WisBlock Base > RAK19007), or
with arduino-cli:

```shell
arduino-cli compile -b rak:zephyr:rak4631 --board-options rak_baseboard=rak19007 sketch/arduino_led_breathing
```
