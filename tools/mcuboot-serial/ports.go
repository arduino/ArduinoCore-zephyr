//go:build !darwin

/*
 * Copyright (c) 2026 RAKwireless Technology Limited
 * SPDX-License-Identifier: Apache-2.0
 */

package main

import (
	"fmt"
	"strings"

	"go.bug.st/serial/enumerator"
)

// findPort returns dev, or another port with the USB ID usb when dev has
// another one or is gone, as on Windows when the device changes its PID.
func findPort(dev, usb string) (string, error) {
	if usb == "" {
		return dev, nil
	}
	ports, err := enumerator.GetDetailedPortsList()
	if err != nil {
		return "", err
	}
	found := ""
	for _, p := range ports {
		if p.IsUSB && strings.EqualFold(p.VID+":"+p.PID, usb) {
			if p.Name == dev {
				return dev, nil
			}
			if found == "" {
				found = p.Name
			}
		}
	}
	if found == "" {
		return "", fmt.Errorf("no serial port with USB ID %s", usb)
	}
	return found, nil
}
