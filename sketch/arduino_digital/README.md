# arduino_digital

Lights the blue LED while the WB_IO1 pin is LOW, using `digitalRead()` and
`digitalWrite()`.

## Hardware

- RAK4631 on a RAK19007 base board, connected over USB.
- A push button between IO1 and GND. IO1 uses the internal pull-up, so no
  resistor is needed.

## Build

Select the RAK19007 base board (Tools > RAKwireless WisBlock Base > RAK19007), or
with arduino-cli:

```shell
arduino-cli compile -b rak:zephyr:rak4631 --board-options rak_baseboard=rak19007 sketch/arduino_digital
```
