# arduino_time

Shows `millis()`, `micros()`, `delay()` and `delayMicroseconds()`. Every
round prints the current time, then measures a `delay()` of N ms and a
`delayMicroseconds()` of N µs. N starts at 1000 and grows by 1000 every
round, and each round ends with a 5 s pause.

## Hardware

RAK4631 on a WisBlock base board, connected over USB. No wiring.
