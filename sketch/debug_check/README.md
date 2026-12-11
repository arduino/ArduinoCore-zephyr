# debug_check

Checks the debug output of a loader built with the debug snippet. Each
command sent on `Serial` triggers one kind of output:

- `l` asks the I2C driver for 1 MHz, which the nRF52840 TWIM does not
  support. With logging in the loader, the log port shows
  `<err> i2c_nrfx_twim: unsupported speed`.
- `p` prints `debug_check: hello from printk` to the log port with
  `printk()`, with or without logging.
- `c` writes through a null pointer. The MPU stops the sketch and the green
  LED blinks 4 fast + 4 slow; press reset to recover.

Any other key except Enter prints the menu again.

## Hardware

- RAK4631 on a WisBlock base board, connected over USB.
- For `c` only: a J-Link or RAKDAP1 to read the fault dump, which stays in
  the USB buffer.

## Build

Build the loader with the debug snippet listed last, for example:

```shell
./extra/build.sh rak4631 -S rui-api opt debug
```

Compile the sketch with the Debug option (Tools > Debug > Debug, or
`--board-options debug=true`). The board then has three USB serial ports:
the sketch's `Serial`, the Zephyr shell and the log port. Open the log port
before the shell port.
