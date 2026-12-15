# rui_api_general

The RUI `System_General` example. `setup()` restores the default settings
with `api.system.restoreDefault()`. Then the sketch prints the device
information and the battery voltage every second, and resets the device with
`api.system.reboot()` after about 20 s.

**This sketch erases settings at every start:** the strings stored with
`set()`, the AT password, the values stored by AT commands, and the LoRaWAN
keys and configuration.

The reset can cut off the `Reboot now..` line, and the USB port disappears for
a moment.

Needs the loader built with the rui-api snippet (`-S rui-api`).

## Hardware

RAK4631 on a WisBlock base board, connected over USB. Connect a battery to see
its voltage.
