@echo off
rem Copyright (c) Arduino s.r.l. and/or its affiliated companies
rem SPDX-License-Identifier: Apache-2.0

rem Write an image over SWD with J-Link Commander, which reads its
rem commands only from a file.
rem Usage: jlink_swd_flash.bat <JLink.exe> <device> <image>

setlocal
set "script=%TEMP%\arduino_swd_flash_%RANDOM%.jlink"
rem one echo per line: a ( ) block would break on paths with ")"
echo r> "%script%"
echo h>> "%script%"
echo loadfile "%~3">> "%script%"
echo r>> "%script%"
echo g>> "%script%"
echo exit>> "%script%"
"%~1" -device %2 -if SWD -speed 4000 -AutoConnect 1 -NoGui 1 -ExitOnError 1 -CommandFile "%script%"
set rc=%ERRORLEVEL%
del "%script%"
exit /b %rc%
