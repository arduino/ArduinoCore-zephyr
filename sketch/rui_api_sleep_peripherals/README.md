# rui_api_sleep_peripherals

Shows how `api.system.sleep.all()` handles the peripherals. The sketch
uses Serial1, Serial2, Wire, SPI, the ADC and the PWM, and every loop:

1. checks that WB_IO2, which `setup()` sets HIGH, is still HIGH
2. scans the Wire bus and prints the address of every device that answers
3. sends one byte on SPI and prints the byte it received
4. reads WB_A0 with the ADC and prints its voltage and the battery voltage
5. turns the blue LED on dimly with the PWM and lets the green LED breathe
   once
6. echoes what Serial1 and Serial2 received since the last wake-up
7. flushes the serial ports and sleeps for 10 s with
   `api.system.sleep.all()`, which suspends the serial ports, Wire, SPI,
   the ADC and the PWM; a falling edge on WB_IO1 ends the sleep early
8. prints how long it slept and whether the timer or WB_IO1 woke it
9. prints how many times the wakeup callback, registered in `setup()`
   with `api.system.sleep.registerWakeupCallback()`, has run: once after
   every sleep, so the count goes up by one every loop

The blue LED shows the PWM sleep: it glows while the device is awake and
goes dark when `all()` puts it to sleep.

Text you type while the device is awake comes back at the next "Serial:"
line, which shows that the ports receive again after a sleep. Text sent
between "Sleeping for..." and "Woke up..." arrives during the sleep and is
lost.

The WB_IO2 check shows that a pin outside the PWM blocks keeps its state
through the LED PWM and the sleep. It must print HIGH from the second loop
on, after the LEDs have used the PWM once.

## Hardware

RAK4631 on a WisBlock base board, don't connected over USB. Connect MOSI
and MISO pins each other.
