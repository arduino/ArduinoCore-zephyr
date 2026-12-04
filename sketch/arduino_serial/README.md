# arduino_serial

Reads a line typed on `Serial1` and echoes it back. The sketch raises the
`Serial1` timeout from the default 1000 ms to 5000 ms with `setTimeout()`;
then every round `readStringUntil('\r')` waits up to 5 s for a line that ends
with CR.

With the rui-api loader, `Serial` starts in AT command mode and `Serial1` in
custom mode.

## Hardware

- RAK4631 on a WisBlock base board, connected over USB.
- A 3.3 V USB-to-UART adapter on `Serial1` (UART0): adapter RX to TXD0
  (P0.20), adapter TX to RXD0 (P0.19), GND to GND.

Open the adapter's port at 115200 baud and set the terminal to send CR at the
end of a line.
