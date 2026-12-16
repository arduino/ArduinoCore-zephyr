/*
 * Copyright (c) 2026 RAKwireless Technology Limited
 * Author: sercan.erat@rakwireless.com
 * SPDX-License-Identifier: Apache-2.0
 */

/* This header only provides the BSP-compatible names! */

#ifndef _VARIANT_MPS2_AN386_
#define _VARIANT_MPS2_AN386_

/*
 * Arm MPS2 with the AN386 (Cortex-M4F) FPGA image, as emulated by the
 * QEMU mps2-an386 machine. It runs the Arduino core without hardware.
 *
 *   D0..D15   CMSDK GPIO0 pins 0..15
 *   D16, D17  FPGAIO USERLED0, USERLED1
 *   D18, D19  FPGAIO USERPB0, USERPB1 (input only)
 *   D20..D26  WisBlock IO1..IO7, on an emulated GPIO controller
 *   D27, D28  WisBlock A0, A1, on an emulated ADC
 *
 *   UART0 ('Serial'):  zephyr,console, the first QEMU -serial port
 *   UART1 ('Serial1')
 *   SBCON ('Wire'):    I2C shield 0
 *
 * The sketch partition is simulated flash at 0x20380000 (480 KB), which
 * QEMU preloads with the sketch. There is no DAC, PWM or SPI.
 */

/*
 * Pin count
 */
#define PINS_COUNT         (29u)
#define NUM_DIGITAL_PINS   (29u)
#define NUM_ANALOG_INPUTS  (2u)
#define NUM_ANALOG_OUTPUTS (0u)

/*
 * LEDs (active high)
 */
#define PIN_LED1 D16 /* USERLED0 */
#define PIN_LED2 D17 /* USERLED1 */

#define LED_BUILTIN PIN_LED1

#define LED_STATE_ON 1

/*
 * WisBlock Base GPIO definitions
 *
 * QEMU does not drive D0..D15 and the buttons, they always read LOW. The
 * WisBlock IO pins are emulated: an input follows its pull resistor, so the
 * GPIO shell of a loader built with the debug snippet can press a button:
 *
 *   gpio conf wisblock-gpio WB_IO1 id    press (pull-down)
 *   gpio conf wisblock-gpio WB_IO1 iu    release (pull-up)
 *
 * Each of these commands also fires an attached interrupt once, whatever its
 * mode. To get one interrupt per press, repeat the press without a release.
 *
 * The analog pins read 0 until the same shell sets their voltage, in mV:
 *
 *   adc_emul wisblock-adc mv 1 1800      WB_A1 (channel 1) at 1.8 V
 */
#define WB_IO1  D20
#define WB_IO2  D21
#define WB_IO3  D22
#define WB_IO4  D23
#define WB_IO5  D24
#define WB_IO6  D25
#define WB_IO7  D26
#define WB_A0   D27
#define WB_A1   D28
#define WB_LED1 PIN_LED1
#define WB_LED2 PIN_LED2

#define LED_GREEN PIN_LED1
#define LED_BLUE  PIN_LED2
#define GREEN_LED PIN_LED1
#define BLUE_LED  PIN_LED2

/*
 * Buttons
 */
#define PIN_BUTTON1 D18 /* USERPB0 */
#define PIN_BUTTON2 D19 /* USERPB1 */

/*
 * SPI and Wire interfaces
 */
#define SPI_INTERFACES_COUNT  0
#define WIRE_INTERFACES_COUNT 1

extern uint32_t SystemCoreClock;

#endif /* _VARIANT_MPS2_AN386_ */
