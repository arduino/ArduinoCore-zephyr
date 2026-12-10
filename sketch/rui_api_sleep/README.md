# rui_api_sleep

Shows the RUI sleep API (`api.system.sleep`). Every loop sleeps for 10 s with
`api.system.sleep.all()`, prints how long it slept and blinks the green LED
for 1 s.

## Hardware

RAK4631 on a WisBlock base board. No wiring.

To measure the sleep current, power the board from a battery with USB
unplugged: USB keeps the 16 MHz clock running.
