# ble_peripheral

A BLE peripheral built with the ArduinoBLE library. It advertises as
`RAK4631` with one service (`19B10000-E8F2-537E-4F6C-D104768A1214`) that
holds a read/write byte characteristic
(`19B10001-E8F2-537E-4F6C-D104768A1214`). Writing a non-zero value turns the
green LED (`LED_BUILTIN`) on, writing `0` turns it off. The blue LED
(`LED_CONN`) is on while a central is connected.

The same example on the Zephyr Bluetooth API is
[zephyr_ble_peripheral](../zephyr_ble_peripheral).

## Hardware

- RAK4631 on a WisBlock base board, connected over USB.
- A phone or PC with a BLE app, for example nRF Connect.

## Build

Install the ArduinoBLE library once:

```shell
arduino-cli lib install ArduinoBLE
```

The sketch needs a loader built without the rui-api snippet: ArduinoBLE needs
the HCI raw interface, which that snippet turns off.

```shell
./extra/build.sh rak4631
```

## Usage

1. Scan for `RAK4631` in the BLE app and connect.
2. Write `01` to the `19B10001-…` characteristic: the green LED turns on.
3. Write `00`: the green LED turns off.
