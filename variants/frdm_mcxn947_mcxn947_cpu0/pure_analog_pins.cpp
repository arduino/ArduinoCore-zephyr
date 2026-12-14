/*
 * Copyright (c) Arduino s.r.l. and/or its affiliated companies
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include "pure_analog_pins.h"

#undef A0
#undef A1

/* analogRead() below maps pin 0/1 to A0 + 0/1: A0/A1 must be consecutive */
static_assert(A1 == A0 + 1, "A0/A1 must be consecutive in adc-pin-gpios");

PureAnalogPin  A0_PURE(0);
PureAnalogPin  A1_PURE(1);

int analogRead(PureAnalogPin pin) {
  return ::analogRead(A0 + pin.get());
}
