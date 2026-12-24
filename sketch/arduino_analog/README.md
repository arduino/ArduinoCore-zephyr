# arduino_analog

Reads a RAK5811 0-5 V analog input module once a second and prints the raw
ADC count and the input voltage.

The sketch powers the RAK5811 through WB_IO1 and reads WB_A1 at 14-bit
resolution. The ADC channel is 12-bit, so `analogRead()` shifts the count
left by 2: it runs from 0 to 16380 in steps of 4. The count is scaled by the
3.6 V ADC full scale and the 5/3 input divider of the RAK5811:

```text
voltage = 3.6 V * count / 16384 * 5 / 3
```

## Hardware

- RAK4631 on a RAK19007 base board, connected over USB.
- RAK5811 in the IO slot, with the voltage to measure (0 to 5 V) on the
  RAK5811 input that is read on WB_A1.

## Build

Select the RAK19007 base board (Tools > RAKwireless WisBlock Base > RAK19007), or
with arduino-cli:

```shell
arduino-cli compile -b rak:zephyr:rak4631 --board-options rak_baseboard=rak19007 sketch/arduino_analog
```
