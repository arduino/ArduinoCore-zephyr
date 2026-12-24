/*
 * Copyright (c) 2026 RAKwireless Technology Limited
 * SPDX-License-Identifier: Apache-2.0
 */

package main

// findPort returns dev: the port enumerator needs cgo on macOS, and macOS
// keeps the port name when the device changes its PID.
func findPort(dev, usb string) (string, error) {
	return dev, nil
}
