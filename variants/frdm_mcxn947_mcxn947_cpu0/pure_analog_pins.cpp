/*
 * Copyright (c) Arduino s.r.l. and/or its affiliated companies
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include "pure_analog_pins.h"

PureAnalogPin A0_PURE(0);
PureAnalogPin A1_PURE(1);

int analogRead(PureAnalogPin pin) {
  return ::analogRead(static_cast<pin_size_t>(FRDM_ANALOG_ONLY_PIN(pin.get())));
}
