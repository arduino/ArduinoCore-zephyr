# rui_api_serial_lock

The RUI `System_Serial_Lock` example. `Serial` starts in AT mode, and the
sketch sets the password `12345678` and locks the port with
`api.system.pword`. The correct password unlocks it, and so does the sketch
after 30 s. The sketch prints the elapsed time every second.

Send `AT+PWORD=12345678` to unlock the port. While the port is locked, every
other command except `AT+LOCK` replies `AT_ERROR`.

The password stays in flash after a reset.

Needs the loader built with the rui-api snippet (`-S rui-api`).

## Hardware

RAK4631 on a WisBlock base board, connected over USB. No wiring.
