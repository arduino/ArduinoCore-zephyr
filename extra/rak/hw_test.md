# Test a RAK4631 by hand

The same tests as `./extra/rak/hw_test.sh`, as single commands. The order
matters: each test starts from the state the one before leaves.

## Before you start

- Connect the board over USB, and a RAKDAP1 to its SWD pins.
- Use the terminal used for `west`, in the `ArduinoCore-zephyr` folder.
- Close the serial monitor before each upload.

Find the board, and set `PORT`. A running sketch has three ports, and the
first one is `Serial`. MCUboot has one port.

```shell
arduino-cli board list
PORT=/dev/cu.usbmodem101
```

On Linux, the port is `/dev/ttyACM0`, and `stty -f` below is `stty -F`.

| What runs              | USB ID      | Sign                     |
| ---------------------- | ----------- | ------------------------ |
| MCUboot in recovery    | `34e1:b631` | blue LED, one port       |
| Loader, sketch, burner | `34e1:4631` | a sketch has three ports |

On macOS, this prints the USB product IDs (17969, 46641, and 516 for the RAKDAP1):

```shell
ioreg -p IOUSB -w0 -l | grep idProduct
```

Build the loader and the sketches once:

```shell
./extra/build.sh rak4631
arduino-cli compile -e -b rak:zephyr:rak4631 sketch/arduino_blinky
arduino-cli compile -e -b rak:zephyr:rak4631:rak_baseboard=rak19007 sketch/arduino_led_breathing
```

To check that blinky runs, open its port. It prints `LED ON` and `LED OFF`,
and the green LED blinks. Leave the monitor with Ctrl+C.

```shell
arduino-cli monitor -p $PORT --config 115200
```

LED breathing prints one line 2 s after the start, which the monitor often
misses. Look at the LEDs instead: they fade.

## 1. Erase the chip

This deletes all settings and LoRaWAN keys.

```shell
pyocd erase -t nrf52840 --chip
pyocd load -t nrf52840 firmwares/rak4631_nrf52840/mcuboot.hex
```

Expected: the blue LED is on, because there is no loader yet.

## 2. Write everything with the RAKDAP1

```shell
arduino-cli burn-bootloader -b rak:zephyr:rak4631 -P cmsis-dap
arduino-cli upload -b rak:zephyr:rak4631 -P cmsis-dap sketch/arduino_blinky
```

Expected: blinky runs. `Error: verify failed` is normal here: the upload
compares first, then writes what differs. Run the upload again: it finds no
difference, and the line is gone.

## 3. Upload over USB

```shell
arduino-cli upload -b rak:zephyr:rak4631 -p $PORT sketch/arduino_led_breathing
arduino-cli upload -b rak:zephyr:rak4631 -p $PORT sketch/arduino_blinky
```

Expected: each upload prints `Loader is up to date` and sends only the sketch,
which takes a few seconds. A changed loader is sent too, which takes about
1.5 minutes.

## 4. Enter recovery

Press the reset button twice, quickly (within 0.5 s). Or, without the button:

```shell
stty -f $PORT 1200
```

Expected: the blue LED is on, and the board has one port. Then:

- Upload blinky as in test 3. Expected: blinky runs.
- Press reset once. Expected: blinky runs again, without recovery.
- Remove all power (USB, RAKDAP1, battery), then connect it again. Expected:
  blinky runs.

## 5. Repair a broken loader

Enter recovery, then write a file that is not a loader in its place:

```shell
mcumgr() {
    tools/mcuboot-serial/mcuboot-serial --conntype serial \
        --connstring "dev=$PORT,baud=115200,mtu=2048" "$@"
}
mcumgr image list
mcumgr image upload -n 1 sketch/arduino_blinky/build/rak.zephyr.rak4631/arduino_blinky.ino.elf-zsk.bin
mcumgr reset
```

Expected: `image list` shows slot 0 with the hash of the loader. After the
reset, the board stays in recovery. Upload blinky as in test 3: this also
sends the loader (about 1.5 minutes), and blinky runs.

## 6. Update MCUboot with the burner app

The burner writes only if the MCUboot on the board differs, so first write one
with another USB name:

```shell
perl -pe 's/RAKwireless RAK4631/RAKwireless RAK0000/' \
    firmwares/rak4631_nrf52840/mcuboot.bin > /tmp/other.bin
pyocd load -t nrf52840 -a 0 /tmp/other.bin
arduino-cli burn-bootloader -b rak:zephyr:rak4631 -P burner_app -p $PORT
```

Expected: the green LED changes once per second. If it blinks fast, the update
failed: do not reset the board, and write MCUboot as in test 2.

Enter recovery with `stty -f $PORT 1200` and check the name. Expected:
`RAKwireless RAK4631`, not `RAK0000`.

```shell
ioreg -p IOUSB -w0 -l | grep "USB Product Name"
```

The burner took the place of the loader. Upload blinky as in test 2 or 3 to
write the loader again.

## 7. Stop at a breakpoint

```shell
arduino-cli compile -e -b rak:zephyr:rak4631:link_mode=static --optimize-for-debug \
    sketch/arduino_blinky
arduino-cli upload -b rak:zephyr:rak4631:link_mode=static -P cmsis-dap sketch/arduino_blinky
arduino-cli debug -b rak:zephyr:rak4631:link_mode=static -P cmsis-dap sketch/arduino_blinky
```

At the `(gdb)` prompt:

```text
hbreak loop
continue
bt 3
delete
monitor reset run
detach
quit
```

Expected: `Breakpoint 1, loop ()`. After `quit`, blinky runs. Compile it again
without `link_mode=static` before the next test.

## 8. Keep the settings

```shell
./extra/build.sh rak4631 -S rui-api
arduino-cli compile -e -b rak:zephyr:rak4631 sketch/rui_api_system
arduino-cli upload -b rak:zephyr:rak4631 -P cmsis-dap sketch/rui_api_system
arduino-cli monitor -p $PORT --config 115200
```

Send `AT+PWORD=12345678` within 60 s. Expected: `OK`.

Set `SET_PASSWORD` to `0` in `rui_api_system.ino`, so that the sketch no longer
sets the password. Compile it again, upload it over USB, and send the command
again:

```shell
arduino-cli compile -e -b rak:zephyr:rak4631 sketch/rui_api_system
arduino-cli upload -b rak:zephyr:rak4631 -p $PORT sketch/rui_api_system
arduino-cli monitor -p $PORT --config 115200
```

Expected: `Loader is up to date`, then `OK` with the saved password. Afterwards
set `SET_PASSWORD` back to `1`, and run `./extra/build.sh rak4631` for the
normal loader.

## 9. Checks without the board

```shell
west rak-checkall --quick
./extra/build.sh mps2_an386 -S cpputest
west rak-unit-check -b mps2_an386
```

Expected: no failed check, and no failed test.

Delete the files that earlier commands left, or the first check reports them:
`twister-out` from the unit tests, and on macOS `boards.local.txt-e` and
`platform.local.txt-e` from `./extra/build.sh`.
