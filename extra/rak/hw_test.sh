#!/bin/bash

# Copyright (c) 2026 RAKwireless Technology Limited
# Author: sercan.erat@rakwireless.com
# SPDX-License-Identifier: Apache-2.0

# Test flashing, updating, recovering and debugging a RAK4631 on the bench:
#
#   erase     erase the whole chip, then write MCUboot. Deletes all
#             settings and LoRaWAN keys.
#   settings  a saved password survives a new sketch (rui-api loader)
#   rakdap    write MCUboot, the loader and blinky with the RAKDAP1
#   usb       upload LED breathing, then blinky, without the loader
#   repair    replace a broken loader over USB
#   burner    update another MCUboot with the burner app
#   debug     stop blinky at a breakpoint
#   checks    repository checks and unit tests, without the board
#   recovery  double tap, single reset, power cycle (asks for help)
#
# Run it from the terminal used for west, with the board and the RAKDAP1
# connected. The output of every step is kept in build/hw_test/. hw_test.md
# lists the commands to run the tests by hand.

cd "$(dirname "$0")/../.." || exit 1

BOARD=rak4631
FQBN=rak:zephyr:$BOARD
FIRMWARE=firmwares/rak4631_nrf52840
BLINKY=sketch/arduino_blinky
BREATHING=sketch/arduino_led_breathing
LOGS=$PWD/build/hw_test
WORK=$(mktemp -d) || exit 1
trap 'kill $TIMER 2> /dev/null; rm -rf "$WORK"' EXIT
trap 'exit 130' INT

APP=0x4631        # USB product ID of the loader, a sketch or the burner
RECOVERY=0xb631   # ... and of MCUboot
PORT=
LOADER=           # loader built by this run: "", plain or rui-api
STEP=0
TIMER=
REASON=

# --- helpers ----------------------------------------------------------------

fail() {
	REASON=$1
	echo "    FAILED: $1"
	return 1
}

# timer <text>: show the time, and the progress of a build, on one line
timer() {
	local start=$SECONDS seconds
	while sleep 1; do
		seconds=$((SECONDS - start))
		printf '\r\033[K  %s  %d:%02d  %s' "$1" $((seconds / 60)) $((seconds % 60)) \
			"$(grep -o '^\[[0-9]*/[0-9]*\]' "$LOG" | tail -n 1)"
	done
}

# step <text> <command...>: run a command, keep its output in $LOG
step() {
	local text=$1 status
	shift
	STEP=$((STEP + 1))
	LOG=$(printf '%s/%02d-%s.log' "$LOGS" $STEP "$TEST")
	echo "\$ $*" > "$LOG"
	printf '  %s' "$text"
	if [ -t 1 ]; then
		timer "$text" &
		TIMER=$!
	fi
	"$@" >> "$LOG" 2>&1 < /dev/null
	status=$?
	if [ -n "$TIMER" ]; then
		kill $TIMER
		wait $TIMER 2> /dev/null
		TIMER=
	fi
	echo
	[ $status -eq 0 ] && return
	tail -n 15 "$LOG" | sed 's/^/    | /'
	fail "$text (see $LOG)"
}

# usb_port <vid> <pid>: print the first serial port of a USB device. A sketch
# has three; the first one is Serial, the others are the shell and the log.
usb_port() {
	arduino-cli board list --json 2> /dev/null | python3 -c '
import json, sys
ports = []
for item in json.load(sys.stdin).get("detected_ports") or []:
	usb = item["port"].get("properties") or {}
	if [usb.get("vid", "").lower(), usb.get("pid", "").lower()] == sys.argv[1:]:
		ports.append(item["port"]["address"])
print(min(ports, key=lambda port: (len(port), port), default=""))
' "$1" "$2"
}

# wait_usb <pid> [<seconds>]: wait for the board and set PORT
wait_usb() {
	local end=$((SECONDS + ${2:-20}))
	while [ $SECONDS -lt $end ]; do
		PORT=$(usb_port 0x34e1 "$1")
		[ -n "$PORT" ] && return
		sleep 0.3
	done
	fail "no USB device 34e1:${1#0x} within ${2:-20} s"
}

need_board() {
	local end=$((SECONDS + 10))
	while [ $SECONDS -lt $end ]; do
		PORT=$(usb_port 0x34e1 $APP)
		[ -n "$PORT" ] || PORT=$(usb_port 0x34e1 $RECOVERY)
		[ -n "$PORT" ] && return
	done
	fail "no RAK4631 on USB"
}

# ask <text>: ask for help, and wait until the board resets
ask() {
	local end=$((SECONDS + 600))
	printf '\a\n  >>> %s\n' "$1"
	while [ -e "$PORT" ]; do
		[ $SECONDS -lt $end ] || { fail "the board did not reset within 10 min"; return; }
		sleep 0.1
	done
}

# serial <expected> <seconds> [<command>]: read PORT until the text arrives,
# sending the command every 2 s. Returns 2 if the text does not arrive.
serial() {
	python3 - "$PORT" "$@" << 'PYTHON'
import os, select, sys, termios, time, tty

port, expected, seconds = sys.argv[1], sys.argv[2], float(sys.argv[3])
command = sys.argv[4] if len(sys.argv) > 4 else None
fd = os.open(port, os.O_RDWR | os.O_NOCTTY | os.O_NONBLOCK)
tty.setraw(fd)
attrs = termios.tcgetattr(fd)
attrs[4] = attrs[5] = termios.B115200
termios.tcsetattr(fd, termios.TCSANOW, attrs)

end, send, text = time.time() + seconds, 0, ""
while time.time() < end and expected not in text:
	if command and time.time() >= send:
		os.write(fd, command.encode() + b"\r\n")
		send = time.time() + 2
	if select.select([fd], [], [], 0.2)[0]:
		text += os.read(fd, 4096).decode(errors="replace")
print(text)
sys.exit(0 if expected in text else 2)
PYTHON
}

touch_1200() {
	if [ "$(uname)" = Darwin ]; then
		stty -f "$PORT" 1200
	else
		stty -F "$PORT" 1200
	fi
}

mcumgr() {
	tools/mcuboot-serial/mcuboot-serial --conntype serial \
		--connstring "dev=$PORT,baud=115200,mtu=2048" "$@"
}

# --- building blocks --------------------------------------------------------

# need_loader <plain|rui-api>: build the loader, if the last build was another
need_loader() {
	[ "$LOADER" = "$1" ] && return
	LOADER=
	rm -rf "$WORK/out"
	if [ "$1" = plain ]; then
		step "Build the loader" ./extra/build.sh $BOARD
	else
		step "Build the loader ($1)" ./extra/build.sh $BOARD -S "$1"
	fi || return
	LOADER=$1
}

# compile <sketch> [<arguments>]
compile() {
	local sketch=$1 name=${1##*/}
	shift
	rm -rf "$WORK/out/$name"
	step "Compile $name" arduino-cli compile -b $FQBN \
		--output-dir "$WORK/out/$name" "$@" "$sketch"
}

# upload_rakdap <sketch> [<arguments>]: write the loader and the sketch
upload_rakdap() {
	local sketch=$1 name=${1##*/}
	shift
	step "Upload $name with the RAKDAP1" arduino-cli upload -b $FQBN -P cmsis-dap \
		--input-dir "$WORK/out/$name" "$@" "$sketch" || return
	sleep 2 # let the old USB port disappear
}

# upload_usb <sketch>: upload the sketch, and the loader if it differs
upload_usb() {
	step "Upload ${1##*/} over USB" arduino-cli upload -b $FQBN -p "$PORT" \
		--input-dir "$WORK/out/${1##*/}" "$1"
}

loader_kept() {
	grep -q "Loader is up to date" "$LOG" || fail "the loader was uploaded again"
}

blinky_runs() {
	wait_usb $APP && step "Check that blinky runs" serial "LED ON" 10
}

no_blinky() {
	serial "LED ON" 6
	[ $? -eq 2 ]
}

# Reads the flash of the running board: no halt, no reset, no unlock by erasing.
mcuboot_matches() {
	local size
	size=$(($(wc -c < $FIRMWARE/mcuboot.bin)))
	pyocd cmd -t nrf52840 -M attach -O auto_unlock=false \
		-c "savemem 0 $size $WORK/mcuboot.bin" &&
		cmp $FIRMWARE/mcuboot.bin "$WORK/mcuboot.bin"
}

# Breakpoints need the static link mode. arduino-cli stops gdb 1 s after the end
# of its input, so the sleep is the time to reach the breakpoint.
gdb_session() {
	{
		printf '%s\n' "set pagination off" "set confirm off" "hbreak loop" continue "bt 3" \
			delete "monitor reset run" detach quit
		sleep 10
	} | arduino-cli debug -b $FQBN --board-options link_mode=static -P cmsis-dap \
		--input-dir "$WORK/out/arduino_blinky" $BLINKY
}

# --- tests ------------------------------------------------------------------

test_erase() {
	need_loader rui-api && step "Erase the chip" pyocd erase -t nrf52840 --chip &&
		step "Write MCUboot" pyocd load -t nrf52840 $FIRMWARE/mcuboot.hex &&
		wait_usb $RECOVERY
}

test_settings() {
	local sketch=$WORK/rui_api_system password=$((10000000 + RANDOM * RANDOM % 90000000))

	cp -R sketch/rui_api_system "$WORK/" &&
		sed -i.bak "s/\"12345678\"/\"$password\"/" "$sketch/rui_api_system.ino" || return
	need_loader rui-api && compile "$sketch" && upload_rakdap "$sketch" &&
		wait_usb $APP || return
	step "Save and use a password" serial $'\nOK\r' 20 "AT+PWORD=$password" || return

	sed -i.bak "s/SET_PASSWORD    1/SET_PASSWORD    0/" "$sketch/rui_api_system.ino"
	grep -q "SET_PASSWORD    0" "$sketch/rui_api_system.ino" ||
		{ fail "SET_PASSWORD not found in the sketch"; return; }
	compile "$sketch" && upload_usb "$sketch" && loader_kept && wait_usb $APP || return
	step "Use the saved password" serial $'\nOK\r' 20 "AT+PWORD=$password"
}

test_rakdap() {
	need_loader plain && compile $BLINKY || return
	step "Write MCUboot" arduino-cli burn-bootloader -b $FQBN -P cmsis-dap || return
	upload_rakdap $BLINKY && blinky_runs || return
	upload_rakdap $BLINKY || return
	! grep -q "verify failed" "$LOG" || { fail "the second upload wrote again"; return; }
	blinky_runs
}

test_usb() {
	need_board && need_loader plain && compile $BLINKY &&
		compile $BREATHING --board-options rak_baseboard=rak19007 || return
	upload_usb $BREATHING && loader_kept && wait_usb $APP &&
		step "Check that blinky is gone" no_blinky || return
	upload_usb $BLINKY && loader_kept && blinky_runs
}

test_repair() {
	need_board && need_loader plain && compile $BLINKY || return
	if [ "$PORT" = "$(usb_port 0x34e1 $APP)" ]; then
		step "Enter recovery (1200 bps)" touch_1200 || return
	fi
	wait_usb $RECOVERY || return
	step "Overwrite the loader" mcumgr image upload -n 1 \
		"$WORK/out/arduino_blinky/arduino_blinky.ino.elf-zsk.bin" &&
		step "Reset" mcumgr reset || return
	sleep 5
	wait_usb $RECOVERY && upload_usb $BLINKY && blinky_runs
}

test_burner() {
	need_loader plain && compile $BLINKY || return
	# the burner writes only if the MCUboot on the board differs
	perl -pe 's/RAKwireless RAK4631/RAKwireless RAK0000/' $FIRMWARE/mcuboot.bin \
		> "$WORK/other.bin"
	! cmp -s $FIRMWARE/mcuboot.bin "$WORK/other.bin" ||
		{ fail "USB name not found in mcuboot.bin"; return; }
	step "Write another MCUboot" pyocd load -t nrf52840 -a 0 "$WORK/other.bin" || return
	sleep 2
	need_board && step "Upload the burner app" arduino-cli burn-bootloader -b $FQBN \
		-P burner_app -p "$PORT" || return
	sleep 10 # the burner is writing
	step "Compare MCUboot with the build" mcuboot_matches || {
		# without MCUboot, the next reset would leave the board dead
		arduino-cli burn-bootloader -b $FQBN -P cmsis-dap >> "$LOG" 2>&1
		return 1
	}
	wait_usb $APP && step "Enter recovery (1200 bps)" touch_1200 &&
		wait_usb $RECOVERY && upload_rakdap $BLINKY && blinky_runs
}

test_debug() {
	need_loader plain && compile $BLINKY --board-options link_mode=static --optimize-for-debug &&
		upload_rakdap $BLINKY --board-options link_mode=static && blinky_runs || return
	step "Stop at a breakpoint in loop()" gdb_session || return
	grep -q "Breakpoint 1, .*loop" "$LOG" || { fail "breakpoint not reached (see $LOG)"; return; }
	sleep 2
	blinky_runs
}

test_checks() {
	local status
	rm -f ./*.local.txt-e # left by build.sh on macOS, and reported by the checks
	step "Quick checks" west rak-checkall --quick || return
	step "Build the unit test loader" ./extra/build.sh mps2_an386 -S cpputest || return
	step "Unit tests (QEMU)" west rak-unit-check -b mps2_an386
	status=$?
	mv twister-out "$LOGS/" # the checks would report it too
	return $status
}

test_recovery() {
	need_board && need_loader plain && compile $BLINKY || return
	ask "Press the reset button twice, quickly." && wait_usb $RECOVERY 60 || return
	upload_usb $BLINKY && blinky_runs || return
	ask "Press the reset button once." && blinky_runs || return
	ask "Remove all power (USB, RAKDAP1, battery), then connect it again." &&
		wait_usb $APP 600 && blinky_runs
}

# --- main -------------------------------------------------------------------

[ -n "$(usb_port 0x0d28 0x0204)" ] || { echo "Connect a RAKDAP1 first."; exit 1; }

rm -rf "$LOGS"
mkdir -p "$LOGS" || exit 1
SUMMARY=
FAILED=0
for TEST in erase settings rakdap usb repair burner debug checks recovery; do
	echo
	echo "== $TEST"
	if "test_$TEST"; then
		SUMMARY+="PASS  $TEST"$'\n'
	else
		SUMMARY+=$(printf 'FAIL  %-9s %s' "$TEST" "$REASON")$'\n'
		FAILED=1
	fi
done

echo
echo "== Result"
printf '%s' "$SUMMARY" | tee "$LOGS/summary.txt"
exit $FAILED
