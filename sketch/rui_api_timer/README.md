# rui_api_timer

The RUI `System_Timer` example. It starts all five timers of
`api.system.timer` in periodic mode: timer #0 fires every 1 s, timer #1 every
2 s, up to timer #4 every 5 s. Every call of the handler prints the time and
the number of the timer.

Needs the loader built with the rui-api snippet (`-S rui-api`).

## Hardware

RAK4631 on a WisBlock base board, connected over USB. No wiring.
