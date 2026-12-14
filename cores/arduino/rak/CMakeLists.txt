# Copyright (c) 2026 RAKwireless Technology Limited
# Author: sercan.erat@rakwireless.com
# SPDX-License-Identifier: Apache-2.0

zephyr_sources_ifdef(CONFIG_RAK_RUI_API
  RAKPword.cpp
  RAKSleep.cpp
  RAKSystem.cpp
  RAKUnifiedApi.cpp
  zephyrRAKSerial.cpp
)
