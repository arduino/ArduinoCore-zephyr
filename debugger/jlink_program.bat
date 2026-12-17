@echo off
rem Copyright (c) Arduino s.r.l. and/or its affiliated companies
rem SPDX-License-Identifier: Apache-2.0

rem Erase flash ranges, then write an image at an address over SWD with
rem J-Link Commander, which reads its commands only from a file.
rem Usage: jlink_program.bat <JLink.exe> <device> <image> <address> [<erase start> <erase end>]...

setlocal
set "jlink=%~1"
set "device=%~2"
set "image=%~3"
set "address=%~4"
set "script=%TEMP%\arduino_program_%RANDOM%.jlink"
echo r> "%script%"
echo h>> "%script%"
:erase
if "%~6"=="" goto load
echo erase %~5 %~6>> "%script%"
shift /5
shift /5
goto erase
:load
echo loadfile "%image%" %address%>> "%script%"
echo r>> "%script%"
echo g>> "%script%"
echo exit>> "%script%"
"%jlink%" -device %device% -if SWD -speed 4000 -AutoConnect 1 -NoGui 1 -ExitOnError 1 -CommandFile "%script%"
set rc=%ERRORLEVEL%
del "%script%"
exit /b %rc%
