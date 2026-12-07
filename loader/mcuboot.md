### How to use MCUmgr:

Install go tool:

```shell
brew install go
```

If a new key will be used, please run following commands:
```shell
cd <rak-arduino-zephyr>
<TOOLCHAIN_BASE>/bin/python3 -m pip install -r bootloader/mcuboot/scripts/requirements.txt
<TOOLCHAIN_BASE>/bin/python3 bootloader/mcuboot/scripts/imgtool.py keygen -k ArduinoCore-zephyr/variants/rak4631_nrf52840/key/arduino_key_ecdsa-p256.pem -t ecdsa-p256
```

# Updating MCU over UART/USB-CDC
Firstly, go must be installed. After that, mcumgr and scripting-tools
can be installed via following command:
```shell
go install github.com/apache/mynewt-mcumgr-cli/mcumgr@latest
go install github.com/arduino/scripting-tools@latest
```

mcumgr path can be find via following command:
```shell
go env GOPATH
```

To test, send a string to the remote target device and have it echo it back:
```shell
mcumgr version
mcumgr --conntype serial --connstring "/dev/cu.usbserial-xxx,baud=115200" echo hello
```

Other commands to update mcu:
```shell
mcumgr --conntype serial --connstring <connection string> image upload -n 1 ../firmwares/rak4631_nrf52840/loader.signed.bin
mcumgr --conntype serial --connstring <connection string> image upload -n 2 ../sketch/arduino_blinky/build/rak.zephyr.rak4631/arduino_blinky.ino.bin-zsk.bin

mcumgr --conntype serial --connstring <connection string> image list
mcumgr --conntype serial --connstring <connection string> image confirm <hash of slot-1 image>
mcumgr --conntype serial --connstring <connection string> reset
```

# Entering serial recovery
A 1200-bps touch on the board's USB port reboots into MCUboot serial
recovery. A sketch handles it after `Serial.begin()`; the loader handles
it when no sketch is on the board or when it is built with `-S debug`.
Without a USB port (the sketch never opens `Serial`, or it has crashed),
double-tap the reset button instead.
