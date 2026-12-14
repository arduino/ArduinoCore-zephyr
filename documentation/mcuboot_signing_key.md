# MCUboot signing key

MCUboot only boots images signed with a key whose public half is built into it. By default the
core uses MCUboot's publicly known development key (`bootloader/mcuboot/root-ec-p256.pem`), so
anyone can sign an image the board accepts. Use your own key for anything shipped.

| Image | Signed with | When |
|---|---|---|
| MCUboot | — (holds the **public** key) | built by `extra/build.sh` |
| loader, burner (`*.signed.bin`) | private key | built by `extra/build.sh` |
| sketch (loader + sketch, `.ino.signed.*`) | private key (`build.signing_key`) | every sketch build |

## 1. Generate a key

The type must match the variant's `SB_CONFIG_BOOT_SIGNATURE_TYPE_*` (ECDSA-P256 for the core's
MCUboot boards):

```sh
# from the core directory
python3 ../bootloader/mcuboot/scripts/imgtool.py keygen -k my-key.pem -t ecdsa-p256
```

Keep `my-key.pem` private and out of the repository.

## 2. Build with it

```sh
./extra/build.sh <board> --key /path/to/my-key.pem
```

Key selection, first match wins:

1. `--key <file>`
2. the only `*.pem` in `variants/<variant>/key/` (more than one: error)
3. MCUboot development key, with a warning

`build.sh` passes the key to sysbuild (`SB_CONFIG_BOOT_SIGNATURE_KEY_FILE`): MCUboot gets the
public key, the loader and the burner are signed with it. It copies the key to
`firmwares/<variant>/` and sets `build.signing_key` in `boards.local.txt`, so sketch builds sign
with the same key.

## 3. Install the new MCUboot

The board's current MCUboot only trusts the old key, so it rejects a burner signed with the new
one: the first switch needs a probe. The image in slot0 is still signed with the old key, so the
new MCUboot finds no bootable image and waits in USB DFU until a sketch is uploaded.

```sh
arduino-cli burn-bootloader -b <fqbn> -P jlink      # or cmsis-dap / stlink
arduino-cli upload -b <fqbn> <sketch>               # loader + sketch, new key
```

Later MCUboot updates built with the same key can use `-P burner_app`
([Burn Bootloader](burn_bootloader.md)).

## Signing sketches

Each sketch build signs the loader + sketch image with `build.signing_key`
(`zephyr-sketch-tool -squash -pem_file`). To sign with a key other than the one the core was
built with, without rebuilding the loader:

```sh
arduino-cli compile -b <fqbn> --build-property build.signing_key=/path/to/my-key.pem <sketch>
```

The board accepts the result only if its MCUboot was built with the matching public key; a
mismatch is erased by MCUboot at boot and the previous image keeps running.
