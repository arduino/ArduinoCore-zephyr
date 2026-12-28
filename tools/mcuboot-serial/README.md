## mcuboot-serial

The mcuboot-serial tool was prepared with the help of Claude Opus 5.5.

The tool is a small [MCUmgr] client for MCUboot serial recovery. The core uses it to
upload the loader and the sketch to boards that run MCUboot. It accepts the
subset of the MCUmgr command line that `platform.txt` uses:

```
mcuboot-serial --conntype serial --connstring "dev=PORT,baud=115200,mtu=2048" image list
mcuboot-serial --conntype serial --connstring "dev=PORT,baud=115200,mtu=2048" image upload -n 1 loader.bin
mcuboot-serial --conntype serial --connstring "dev=PORT,baud=115200,mtu=2048" reset
```

Connection string keys:

- `dev`: serial port.
- `baud`: baud rate, 115200 by default.
- `mtu`: largest SMP frame the device accepts, 512 by default. It must not be
  larger than MCUboot's `CONFIG_BOOT_SERIAL_MAX_RECEIVE_SIZE`.
- `usb`: USB ID of the port, as `VID:PID`. On Windows and Linux the tool waits
  for a port with this ID and uses it when `dev` has another ID or is gone,
  because Windows gives the device a new COM port when its PID changes. macOS
  keeps the port name, so `usb` has no effect there.

`--timeout` sets the seconds to wait for the port and for each response,
10 by default.

[MCUmgr]: https://docs.zephyrproject.org/latest/services/device_mgmt/mcumgr.html

### Building manually

To build the tool, you need to have the Go programming language installed; make
sure you have the `go` command available in your PATH. Then, use the `go build`
command to build the tool for your platform.

To build the full set of binaries for all platforms, run
`extra/package_tool.sh tools/mcuboot-serial` from the repository root.
