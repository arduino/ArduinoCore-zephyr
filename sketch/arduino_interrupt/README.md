# arduino_interrupt

Toggles an LED from a pin interrupt (`attachInterrupt()`, `FALLING`): every
HIGH-to-LOW edge on WB_IO1 toggles the green LED, every HIGH-to-LOW edge on
WB_IO2 toggles the blue LED.

## Hardware

- RAK4631 on a RAK19007 base board, connected over USB.
- Two push buttons: one between IO1 and GND, one between IO2 and GND. Both
  pins use the internal pull-up, so no resistors are needed.

WB_IO2 also switches the 3V3_S power of the sensor slots, so pressing its
button turns that rail off. A bouncing button can toggle an LED more than
once per press.

## Build

Select the RAK19007 base board (Tools > RAKwireless WisBlock Base > RAK19007), or
with arduino-cli:

```shell
arduino-cli compile -b rak:zephyr:rak4631 --board-options rak_baseboard=rak19007 sketch/arduino_interrupt
```
