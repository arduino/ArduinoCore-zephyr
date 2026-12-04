# rui_api_system

Prints the values of the RUI system API (`api.system`) once, from `setup()`:
the version strings and the device information.

## Hardware

RAK4631 on a WisBlock base board, connected over USB. No wiring.

## Build

The sketch needs a loader built with the rui-api snippet (apply the patches
from "Loader snippets" in [README.rak.md](../../README.rak.md) section 3
first):

```shell
./extra/build.sh rak4631 -S rui-api
```

Without it, the sketch only prints how to build that loader.
