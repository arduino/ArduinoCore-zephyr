# wisblock_rak1901

Reads the RAK1901 temperature and humidity sensor (Sensirion SHTC3) once a
second and prints the relative humidity and the temperature with their
checksum results.

Based on the WisBlock RAK1901 example
(`examples/common/sensors/RAK1901_Temperature_Humidity_SHTC3` in
https://github.com/RAKWireless/WisBlock). Module documentation:
https://docs.rakwireless.com/product-categories/wisblock/rak1901/quickstart/

## Hardware

- RAK4631 on a WisBlock base board (for example RAK19007), connected over
  USB.
- RAK1901 in a sensor slot. It runs from VDD, so it does not need the 3V3_S
  rail switched by WB_IO2.

## Build

Install the SHTC3 library once:

```shell
arduino-cli lib install "SparkFun SHTC3 Humidity and Temperature Sensor Library@1.1.4"
```
