# zephyr_ble_peripheral

A BLE peripheral built directly on the Zephyr Bluetooth host API, without
ArduinoBLE. It advertises as `RAK4631` with one service
(`19B10000-E8F2-537E-4F6C-D104768A1214`) that holds a read/write one-byte
characteristic (`19B10001-E8F2-537E-4F6C-D104768A1214`). Writing a non-zero
byte turns the green LED (`LED_BUILTIN`) on, writing `0` turns it off. The
blue LED (`LED_CONN`) is on while a central is connected, and advertising
restarts after a disconnect.

The same example on ArduinoBLE is [ble_peripheral](../ble_peripheral).

## Hardware

- RAK4631 on a WisBlock base board, connected over USB.
- A phone or PC with a BLE app, for example nRF Connect.

## Build

The sketch needs a loader built with the zephyr-ble snippet:

```shell
./extra/build.sh rak4631 -S zephyr-ble
```

Without it, the sketch only prints how to build that loader.

## Usage

1. Scan for `RAK4631` in the BLE app and connect.
2. Write `01` to the `19B10001-…` characteristic: the green LED turns on.
3. Write `00`: the green LED turns off.
