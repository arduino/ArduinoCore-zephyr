# periodical_uplink

A LoRaWAN class A end device on RZI. It joins over OTAA in the EU868 region,
turns ADR on and then sends an unconfirmed 4-byte counter (highest byte
first) on port 101 every 60 s. The green LED blinks until the join succeeds;
the LoRaWAN stack retries a failed join attempt on its own.

The same device on the Zephyr LoRaWAN stack is [lorawan](../../lorawan).

## Hardware

- RAK4631 on a WisBlock base board, connected over USB.
- A LoRa antenna on the RAK4631. Do not transmit without one.
- An EU868 gateway in range, connected to a LoRaWAN network server.
