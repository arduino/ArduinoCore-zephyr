# rui_api_system

Shows the RUI system API (`api.system`). From `setup()`, the sketch prints the
version strings and the device information once, then sets up the RUI AT
command port and its password (`api.system.pword`).

`Serial` starts in AT mode (`RAK_AT_MODE`): the bytes typed on it go to the
RZI AT service, not to `read()`. The sketch locks the port with
`Serial.lock(true)` before `Serial.begin()`, so that it is never open after a
reset, and sets the password to `12345678` with `api.system.pword.set()`.
After 60 s it unlocks the port with `api.system.pword.unlock()`.

## Hardware

RAK4631 on a WisBlock base board, connected over USB. No wiring.

## Test

Open the USB port at 115200 baud; any line ending works (CR, LF or CR+LF).
The sketch prints the version strings and the device information, then:

```text
AT mode:                    yes
Too long password rejected: yes
Password set:               yes
Port locked: send AT+PWORD=12345678 to unlock it
```

Then send, within 60 s:

| Send                | Expected reply                 |
| ------------------- | ------------------------------ |
| `AT+APIVER=?`       | `AT_ERROR` (locked)            |
| `AT+PWORD=?`        | `AT_ERROR` (locked)            |
| `AT+PWORD=00000000` | `AT_PARAM_ERROR`               |
| `AT+PWORD=12345678` | `OK` (unlocks)                 |
| `AT+LOCK=?`         | `AT+LOCK=unlocked`             |
| `AT+PWORD=?`        | `AT+PWORD=12345678`            |
| `AT+LOCK`           | `OK` (locks again)             |
| `AT+LOCK=?`         | `AT+LOCK=locked`               |

After 60 s the sketch prints `Port unlocked by the sketch`, and
`AT+LOCK=?` replies `AT+LOCK=unlocked`. The sketch never prints
`Unexpected: read() got ...`.

To check that the password survives a reset, set `SET_PASSWORD` to `0`,
upload the sketch again, and unlock with `AT+PWORD=12345678`. Then change it
with `AT+PWORD=abcd` while unlocked, press reset, and unlock with
`AT+PWORD=abcd`.
