## Zephyr Sketch Tool

This tool converts various binary files into a format that can be used
by the Zephyr loader.

The loader expects to find a specific header in a fixed location in the binary
file, with information about the sketch and the build options chosen by the
user. The location of the header was selected so that it affects unused bytes
in the ELF file format; when dealing with binary files, 16 bytes are added at
the beginning to reserve space for the header.

### Getting the tool

If you have installed the Arduino IDE and the Arduino core for Zephyr, you can
find the pre-built files in the `.arduino15/packages/arduino/tools/` folder in
your home directory. You can directly use the tool from there.

### Building manually

To build the tool, you need to have the Go programming language installed; make
sure you have the `go` command available in your PATH. Then, use the `go build`
command to build the tool for your platform.

To build the full set of binaries for all platforms, run the `package_tool.sh`
script in the parent directory with `../package_tool.sh`, or provide the path
to this directory as an argument.

### Signing a standalone MCUboot image

Use `--sign` to sign a binary that already reserves space for an MCUboot header:

```sh
zephyr-sketch-tool --sign --pem_file development-key.pem \
  --image_version 1.1.1.0 --header_size 0x400 --slot_size 0x100000 \
  --output zephyr.signed.bin zephyr.bin
```

This writes the MCUboot header and appends SHA-256, key hash, and ECDSA P-256
signature TLVs. The payload and the remaining header padding are preserved;
no sketch metadata or DFU padding is added. `--image_version` accepts both
`major.minor.revision.build` and `major.minor.revision+build`.

The first 32 bytes of the input, where the MCUboot header is written, must be
zero: an image that is already signed is refused.

`--sign` requires an explicit output, header size, slot size, and a PEM-encoded
SEC1 ECDSA P-256 private key. Errors, including an image that exceeds the slot,
return a nonzero exit status. It cannot be combined with `--squash` or `--ota`.

### Squashing the loader and the sketch

Use `--squash` to pack the loader and the sketch in a single signed MCUboot
image, stored in one slot:

```sh
zephyr-sketch-tool --squash --loader_bin loader.bin --pem_file development-key.pem \
  --image_version 1.0.0.0 --header_size 0x400 --slot_size 0x100000 \
  --erase_size 0x2000 sketch.ino.bin
```

The loader binary must reserve a blank MCUboot header of `--header_size`
bytes, as built by sysbuild. The signed image is written to the sketch name
with a `.signed` modifier. `--slot_size` is the maximum size of the signed
image, `--erase_size` the flash erase size.

After the 32 bytes of the MCUboot header, the tool stores a layout record
(sketch offset, erase size, number of erase blocks used by the sketch and its
signature, and a flag telling if the sketch starts on an erase block boundary)
that the loader reads at runtime; its format is described in
`loader/sketch_layout.h`.

With `--dfu_offset N`, the squashed image is also written with a `.signed.dfu`
modifier, starting with `N` bytes of `0xFF`. MCUboot's swap-using-offset mode
expects an update one sector into the secondary slot, while its USB DFU writes
the download from the start of the slot: this copy lands the image at the
right place.
