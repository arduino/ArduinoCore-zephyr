# MCUboot on the RAK4631

Normal uploads use `arduino-cli`, see `README.rak.md`. The commands below
talk to MCUboot directly. Run them from the root of this repository.

## Use another signing key

```shell
<TOOLCHAIN_BASE>/bin/python3 -m pip install -r ../bootloader/mcuboot/scripts/requirements.txt
<TOOLCHAIN_BASE>/bin/python3 ../bootloader/mcuboot/scripts/imgtool.py keygen -k variants/rak4631_nrf52840/key/arduino_key_ecdsa-p256.pem -t ecdsa-p256
```

## Install the tools

Uploads need `mcuboot-serial` and `scripting-tools`. Install Go, then:

```shell
(cd tools/mcuboot-serial && go build)
go install github.com/arduino/scripting-tools@latest
```

`scripting-tools` goes to the `bin` folder of `go env GOPATH`. Set the
folders of both tools in `platform.local.txt`:

```text
runtime.tools.mcuboot-serial.path={runtime.platform.path}/tools/mcuboot-serial
runtime.tools.scripting-tools.path=/path/to/go/bin
```

## Update the loader and the sketch

Enter serial recovery first (see below), then:

```shell
mcuboot_serial() {
    tools/mcuboot-serial/mcuboot-serial --conntype serial \
        --connstring "dev=<port>,baud=115200,mtu=2048" "$@"
}
mcuboot_serial image list
mcuboot_serial image upload -n 1 firmwares/rak4631_nrf52840/loader.signed.bin
mcuboot_serial image upload -n 3 sketch/arduino_blinky/build/rak.zephyr.rak4631/arduino_blinky.ino.elf-zsk.bin
mcuboot_serial reset
```

Image 1 is the loader and image 3 is the sketch.

## Enter serial recovery
A 1200-bps touch on the board's USB port reboots into MCUboot serial
recovery. A sketch handles it after `Serial.begin()`; the loader handles
it when no sketch is on the board or when it is built with `-S debug`.
Without a USB port (the sketch never opens `Serial`, or it has crashed),
double-tap the reset button instead.

MCUboot and the loader share the flash map and the boot-mode area in RAM.
When either changes (`rak4631_nrf52840_partitions.dtsi`,
`rak4631_nrf52840_bootmode.dtsi`), flash both and the sketch again with a
RAKDAP1.
