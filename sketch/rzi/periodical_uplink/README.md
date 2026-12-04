# periodical_uplink

A LoRaWAN class A end device on RZI. It joins over OTAA in the EU868 region,
turns ADR on and then sends an unconfirmed 4-byte counter (highest byte
first) on port 101 every 60 s. The green LED blinks until the join succeeds;
a failed join is retried after 5 s.

The same device on the Zephyr LoRaWAN stack is [lorawan](../../lorawan).

## Hardware

- RAK4631 on a WisBlock base board, connected over USB.
- A LoRa antenna on the RAK4631. Do not transmit without one.
- An EU868 gateway in range, connected to a LoRaWAN network server.

## Build

Fill in `dev_eui`, `join_eui` and `app_key` (and `gen_app_key` if your
network uses one) at the top of the sketch with the OTAA credentials from
your network server. The region, class, ADR, data rate, uplink port and
interval are `#define`s at the top of the sketch as well.

The sketch needs a loader built with the rui-api snippet (apply the patches
from "Loader snippets" in [README.rak.md](../../../README.rak.md) section 3
first):

```shell
./extra/build.sh rak4631 -S rui-api
```

Without it, the sketch only prints how to build that loader.
