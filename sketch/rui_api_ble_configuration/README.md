# rui_api_ble_configuration

The RUI `BLE_Configuration` example. It starts advertising, sets the TX power
(8 dBm), the advertising interval (2000 ms) and the name (`RAKBLE-4631`) with
`api.ble.settings`, and starts advertising again for 60 s. Then it reads the
configuration and the MAC address back and prints them.

The RUI original starts with `api.ble.uart.start(0)`, which also adds the BLE
UART service. This core has no `api.ble.uart`, so the sketch uses
`api.ble.advertise.start(0)`: a central can connect, but finds no UART
service.

Needs the loader built with the rui-api snippet (`-S rui-api`).

## Hardware

- RAK4631 on a WisBlock base board, connected over USB. No wiring.
- A phone or PC with a BLE app, for example nRF Connect.

## Test

Open the USB port at 115200 baud and scan with the BLE app: `RAKBLE-4631`
appears, with the MAC address that the sketch prints, and disappears about
60 s after the reset. With an interval of 2 s it can take a few seconds to
appear.

The sketch prints `STOP Advertising` after the 60 s, and also when a central
connects. After a disconnect it prints `START Advertising`, and advertises for
another 60 s.
