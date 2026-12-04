# lorawan

A LoRaWAN class A end device on the Zephyr LoRaWAN stack. It joins over OTAA
in the EU868 region, then sends a 4-byte counter (highest byte first) on port
2 every 30 s. Every fifth uplink is confirmed and carries a link check
request. ADR is on, and the device asks the network for the time after the
join. The green LED blinks while the sketch runs.

A failed join is retried after 10 s, or after 30 s while the duty cycle
blocks it.

The same device on RZI is [rzi/periodical_uplink](../rzi/periodical_uplink).

## Hardware

- RAK4631 on a WisBlock base board, connected over USB.
- A LoRa antenna on the RAK4631. Do not transmit without one.
- An EU868 gateway in range, connected to a LoRaWAN network server.

## Build

Fill in `dev_eui`, `join_eui` and `app_key` at the top of the sketch with the
OTAA credentials from your network server. For another region, change
`LORAWAN_REGION_EU868` in `setup()`.

The sketch needs a loader built without the rui-api snippet, which replaces
the Zephyr LoRaWAN stack with RZI:

```shell
./extra/build.sh rak4631
```

With the rui-api loader, the sketch only prints how to build the right one.
