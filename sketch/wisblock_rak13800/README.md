# wisblock_rak13800

An HTTP client on the RAK13800 Ethernet module (WIZnet W5100S). It gets an IP
address over DHCP, sends `GET /search?q=arduino` to `www.google.com`, prints
the response and then the number of bytes received and the transfer rate. If
DHCP fails, it uses the static address 192.168.0.177 (DNS 192.168.0.1).

Module documentation:
https://docs.rakwireless.com/product-categories/wisblock/rak13800/quickstart/

## Hardware

- RAK4631 on a RAK19007 base board, connected over USB.
- RAK13800 in the IO slot. The sketch powers it with WB_IO2, resets it with
  WB_IO3 and selects it with `SS` (WB_SPI_CS).
- An Ethernet cable to a network with DHCP and internet access.

## Build

Install the RAK13800-W5100S library from its git repository; the Library
Manager only has an old release:

```shell
arduino-cli config set library.enable_unsafe_install true
arduino-cli lib install --git-url https://github.com/RAKWireless/RAK13800-W5100S.git#1.0.4
```

Select the RAK19007 base board (Tools > RAKwireless WisBlock Base > RAK19007), or
with arduino-cli:

```shell
arduino-cli compile -b rak:zephyr:rak4631 --board-options rak_baseboard=rak19007 sketch/wisblock_rak13800
```
