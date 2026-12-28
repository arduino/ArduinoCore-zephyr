module github.com/arduino/mcuboot-serial

go 1.25.0

require (
	github.com/arduino/ArduinoCore-zephyr/tools/lib/cli v0.0.0
	github.com/fxamacker/cbor/v2 v2.10.0
	go.bug.st/serial v1.8.0
)

require (
	github.com/x448/float16 v0.8.4 // indirect
	golang.org/x/sys v0.43.0 // indirect
)

replace github.com/arduino/ArduinoCore-zephyr/tools/lib/cli => ../lib/cli
