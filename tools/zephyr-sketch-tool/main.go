// Copyright (c) Arduino s.r.l. and/or its affiliated companies
// SPDX-License-Identifier: Apache-2.0

package main

import (
	"bytes"
	"crypto/elliptic"
	"encoding/binary"
	"flag"
	"fmt"
	"os"
	"path/filepath"
	"strings"

	"github.com/arduino/ArduinoCore-zephyr/tools/lib/cli"
)

// MCUboot Header & Configuration Constants
const (
	ImageMagic   uint32 = 0x96f3b83d
	TlvInfoMagic uint16 = 0x6907
	TlvKeyHash   uint8  = 0x01
	TlvSha256    uint8  = 0x10
	TlvEcdsa256  uint8  = 0x22
	// TLV area: info header + SHA256 + KEYHASH + ECDSA-P256 (DER, at most 72 B)
	TlvMaxLen uint32 = 4 + (4 + 32) + (4 + 32) + (4 + 72)
)

type ImageVersion struct {
	Major    uint8
	Minor    uint8
	Revision uint16
	BuildNum uint32
}

type ImageHeader struct {
	Magic     uint32
	LoadAddr  uint32
	HdrSize   uint16
	PTLVSize  uint16
	ImageSize uint32
	Flags     uint32
	Version   ImageVersion
	Pad1      uint32
}

func main() {
	cli.Init("zephyr-sketch-tool")

	var output = flag.String("output", "", "Output file (required with --sign; default: add -zsk.bin suffix)")
	var debug = flag.Bool("debug", false, "Enable debugging mode")
	var immediate = flag.Bool("immediate", false, "Start sketch immediately [UNO Q]")
	var wait_for_app = flag.Bool("wait_for_app", false, "Wait for the app to start [UNO Q]")
	var linked = flag.Bool("prelinked", false, "Provided file has already been linked to Zephyr")
	var force = flag.Bool("force", false, "Ignore safety checks and overwrite the header")
	var add_header = flag.Bool("add_header", false, "Add space for the header to the file")

	// OTA mode: produce .ota update files from a mangled sketch + loader.
	var ota = flag.Bool("ota", false, "OTA mode: produce .ota update files")
	var otaLoader = flag.String("ota-loader", "", "[ota] loader binary path")
	var otaSketch = flag.String("ota-sketch", "", "[ota] sketch binary path (the mangled -zsk.bin artifact)")
	var otaOffset = flag.String("ota-offset", "", "[ota] sketch offset in merged binary (hex)")
	var otaMagic = flag.String("ota-magic", "", "[ota] board magic number (hex, 32-bit)")

	// Standalone MCUboot signing, without sketch processing.
	var sign = flag.Bool("sign", false, "Sign a standalone MCUboot image with a reserved header")
	var headerSize = flag.Uint("header_size", 0, "[sign, squash] Reserved MCUboot header size in bytes")
	var slotSize = flag.Uint("slot_size", 0, "[sign, squash] Maximum signed image size in bytes")

	// Squash / Sign flags
	var squash = flag.Bool("squash", false, "Squash the loader and sketch, then sign the image")
	var loader_bin = flag.String("loader_bin", "", "Path to the binary loader to be used")
	var pem_file = flag.String("pem_file", "", "Path to the PEM file containing keys")
	var erase_size = flag.Uint("erase_size", 0, "[squash] Flash erase size in bytes")
	var image_version = flag.String("image_version", "1.0.0.0", "Image version for the header (default 1.0.0.0)")
	var dfu_offset = flag.Uint("dfu_offset", 0, "[squash] Also write a .signed.dfu copy starting with this many 0xFF bytes")

	cli.ParseFlags()

	if *sign {
		if *squash || *ota || flag.NArg() != 1 || *output == "" {
			cli.Fatal("--sign requires one input file and --output, and cannot be combined with --squash or --ota")
		}
		if err := signStandalone(flag.Arg(0), *output, *pem_file, *image_version, *headerSize, *slotSize); err != nil {
			cli.Fatal("%v", err)
		}
		return
	}

	if *ota {
		// Note: runOTA is assumed to be defined elsewhere in the package.
		if err := runOTA(*otaLoader, *otaSketch, *otaOffset, *otaMagic, *otaSketch); err != nil {
			cli.Fatal("%v", err)
		}
		return
	}

	// Intercept empty sketch with --squash enabled
	if *squash && flag.NArg() == 0 {
		if *loader_bin == "" {
			cli.Fatal("--loader_bin is required when --squash is used")
		}
		fmt.Printf("Running squash process without a sketch file.\n")
		signAndSquash(*loader_bin, "", *pem_file, *erase_size, *headerSize, *slotSize, *image_version, 0)
		return
	}

	if flag.NArg() != 1 {
		fmt.Fprintf(os.Stderr, "Usage: %s [flags] <filename>\n", os.Args[0])
		flag.PrintDefaults()
		cli.Fatal("expected exactly one file argument")
	}
	filename := flag.Arg(0)

	// Read the file content
	content, err := os.ReadFile(filename)
	if err != nil {
		cli.Fatal("reading file: %v", err)
	}

	var ELF_HEADER = []byte{0x7f, 0x45, 0x4c, 0x46}
	var elf_header_found = bytes.HasPrefix(content, ELF_HEADER)
	if *add_header || (!*force && !elf_header_found) {
		fmt.Printf("File does not have an ELF header, adding empty space\n")

		var newContent = make([]byte, len(content)+16)
		copy(newContent[16:], content)
		content = newContent
	}

	if len(content) < 16 {
		cli.Fatal("%s: file too short (%d bytes)", filename, len(content))
	}

	// Create and fill custom header
	var header struct {
		ver   uint8  // @ 0x07
		len   uint32 // @ 0x08
		magic uint16 // @ 0x0c
		flags uint8  // @ 0x0e
	}

	header.ver = 1
	header.magic = 0x2341 // Arduino USB VID
	header.len = uint32(len(content))

	header.flags = 0
	if *debug {
		header.flags |= 0x01
	}
	if *linked {
		header.flags |= 0x02
	}
	if *immediate {
		header.flags |= 0x04
	}
	if *wait_for_app {
		header.flags |= 0x08
	}

	// Use backward compatible binary.Write via buffer to support Go versions < 1.23
	var headerBuf bytes.Buffer
	err = binary.Write(&headerBuf, binary.LittleEndian, header)
	if err != nil {
		cli.Fatal("encoding header: %v", err)
	}
	headerBytes := headerBuf.Bytes()

	// Bytes 7 to 15 are free to use in current ELF specification. We will
	// use them to store the debug and linked flags.
	// Check if the target area is empty
	if !*force {
		for i := 7; i < 16; i++ {
			if content[i] != 0 {
				cli.Fatal("%s: target ELF header area is not empty, use -force to overwrite", filename)
			}
		}
	}

	// Change the header bytes in the content
	copy(content[7:16], headerBytes)

	// Create a new filename for the copy
	newFilename := *output
	if newFilename == "" {
		newFilename = filename + "-zsk.bin"
	}

	// Write the new content to the new file
	err = os.WriteFile(newFilename, content, 0644)
	if err != nil {
		cli.Fatal("writing to file: %v", err)
	}

	fmt.Printf("File %s saved as %s\n", filename, newFilename)

	// If squash is requested, execute the signing phase
	// newFilename acts as the sketch_bin_file
	if *squash {
		if *loader_bin == "" {
			cli.Fatal("--loader_bin is required when --squash is used")
		}
		signAndSquash(*loader_bin, newFilename, *pem_file, *erase_size, *headerSize, *slotSize, *image_version, *dfu_offset)
	}
}

/*
 *  The loader binary file (zephyr.bin of the loader image, NOT the signed
 *  version, to avoid having the TLV part of the loader in the final image)
 *  produced by sysbuild has already an initial padding of header_size bytes.
 *  This is done to have a binary file that is ready for the signing phase: a
 *  blank MCUboot header is already provided and can simply be written with the
 *  correct information.
 *  The first 32 bytes of the header are written, followed by the layout record
 *  of the sketch (see loader/sketch_layout.h), and the TLV section containing
 *  signature information is added at the end of the image.
 *  If the loader is padded to a multiple of the erase size, the sketch starts
 *  on an erase block boundary and the layout record tells it to the loader.
 */
func signAndSquash(loaderBinFile string, sketchBinFile string, pemFile string, eraseSize uint, headerSize uint, slotSize uint, versionStr string, dfuOffset uint) {
	fmt.Printf("\n--- Starting Squash & Sign Process ---\n")
	var output_file string = "undefined"

	// MCUboot header (32 B) + sketch layout record written at 32..47
	const minHeaderSize = 48
	if headerSize < minHeaderSize || headerSize > 0xFFFF {
		cli.Fatal("-header_size must be %d..65535 when -squash is used", minHeaderSize)
	}
	if eraseSize == 0 {
		cli.Fatal("-erase_size is required when -squash is used")
	}
	if slotSize == 0 {
		cli.Fatal("-slot_size is required when -squash is used")
	}
	header_size := uint32(headerSize)

	var loader_bin []byte
	var sketch_bin []byte
	var err error

	/*
	 * READING LOADER BINARY FILE
	 * ---------------------------*/
	fmt.Printf("+++ Loader file (%s) found!\n", loaderBinFile)
	loader_bin, err = os.ReadFile(loaderBinFile)
	if err != nil {
		cli.Fatal("reading loader binary file: %v", err)
	}

	/*
	 * Building output filename
	 * ----------------------------------------------- */
	/*
	 * If the sketch file binary is provided then the output name will be
	 * <sketch-filename>.signed.bin (this will however contain loader + sketch).
	 * If the sketch file is not provided then a file is created in
	 * <cache>/arduino/firmwares
	 */
	if sketchBinFile != "" {
		output_file = AddSignedModifier(sketchBinFile)
	} else {
		output_loader_path, ok := OutLoaderSignedPath()
		if !ok {
			cli.Fatal("while creating cache folder")
		}
		output_loader_file := filepath.Join(output_loader_path, filepath.Base(loaderBinFile))
		output_file = OutPathFromBin(output_loader_file)
	}

	/*
	 * CALCULATING LOADER SIZE
	 * ---------------------------*/
	loader_len := uint32(len(loader_bin))
	fmt.Printf("   >>> Loader size %d (0x%08X)\n", loader_len, loader_len)

	/*
	 * READING SKETCH BINARY FILE
	 * ---------------------------*/
	var sketch_len uint32 = 0
	if sketchBinFile != "" {
		fmt.Printf("+++ Sketch file (bin) %s found!\n", sketchBinFile)
		sketch_bin, err = os.ReadFile(sketchBinFile)
		if err != nil {
			cli.Fatal("reading sketch binary file: %v", err)
		}
		sketch_len = uint32(len(sketch_bin))
	} else {
		fmt.Println("WARNING: sketch bin file not defined")
	}

	fmt.Printf("   >>> sketch len = %d (0x%08X)\n", sketch_len, sketch_len)

	/*
	 * CALCULATING SKETCH OFFSET
	 * -------------------------*/
	fmt.Println("--- SUMMARY:")
	sketch_offset := loader_len
	fmt.Printf("   >>> sketch offset = %d (0x%x)\n", sketch_offset, sketch_offset)

	/*
	 * Getting total size available
	 * ---------------------------- */
	total_size := loader_len + sketch_len
	fmt.Printf("   >>> total size = %d (0x%08X)\n", total_size, total_size)

	/*
	 * MAKE NEW IMAGE
	 * ----------------*/
	image := make([]byte, total_size)

	/* COPY LOADER */
	copy(image, loader_bin)

	/* COPY SKETCH (if present) */
	copy(image[loader_len:], sketch_bin)

	/*
	 * VERIFY THE RESERVED HEADER AREA IS BLANK
	 * -----------------------------------------
	 * The loader is expected to provide a blank (all-zero) MCUboot header
	 * area, written here, including the layout record of the sketch.
	 * --------------------------------------------------- */
	if err := requireBlankHeader(image, header_size); err != nil {
		cli.Fatal("%v", err)
	}

	/* LOAD AND PARSE THE PRIVATE KEY */
	key, err := readSigningKey(pemFile)
	if err != nil {
		cli.Fatal("%v", err)
	}

	if key.Curve != elliptic.P256() {
		cli.Fatal("%s is not an ECDSA P-256 key (TLV 0x22 requires P-256)", pemFile)
	}

	/* WRITE INTO THE PADDING THE INFORMATION */
	erase := uint32(eraseSize)
	binary.LittleEndian.PutUint32(image[32:36], sketch_offset)
	binary.LittleEndian.PutUint32(image[36:40], erase)

	// Round up, including the TLV area appended after the image so the
	// erased region also covers the trailing signature/hash metadata.
	block_num := (sketch_len + TlvMaxLen + erase - 1) / erase
	binary.LittleEndian.PutUint32(image[40:44], block_num)

	/* 2: the sketch starts on an erase block boundary, 1: it shares its first block with the loader */
	var align_flag uint32 = 1
	if sketch_offset%erase == 0 {
		align_flag = 2
	}
	binary.LittleEndian.PutUint32(image[44:48], align_flag)

	// signingVersion is shared with --sign and validates the version string
	// rather than silently defaulting it.
	imgVersion, err := signingVersion(versionStr)
	if err != nil {
		cli.Fatal("%v", err)
	}

	// Metadata is complete; use the same MCUboot signer as standalone images.
	signed, err := signMCUbootImage(image, key, uint16(header_size), imgVersion)
	if err != nil {
		cli.Fatal("%v", err)
	}

	// Size Validation & Save
	if uint64(len(signed)) > uint64(slotSize) {
		cli.Fatal("final image size (%d) exceeds the maximum image size (%d)", len(signed), slotSize)
	}

	err = os.WriteFile(output_file, signed, 0644)
	if err != nil {
		cli.Fatal("failed to write output file (%s): %v", output_file, err)
	}

	fmt.Println("   === IMAGE built and signed successfully")
	fmt.Printf("   === Output file: %s\n", output_file)

	/*
	 * MCUboot swap-using-offset expects an update one sector into the
	 * secondary slot, but its USB DFU writes the download from the start of
	 * the slot: give DFU a copy with that sector left erased in front.
	 */
	if dfuOffset > 0 && sketchBinFile != "" {
		dfuImg := append(bytes.Repeat([]byte{0xFF}, int(dfuOffset)), signed...)
		dfuFile := strings.Replace(output_file, ".signed.", ".signed.dfu.", 1)
		if err := os.WriteFile(dfuFile, dfuImg, 0644); err != nil {
			cli.Fatal("failed to write DFU file (%s): %v", dfuFile, err)
		}
		fmt.Printf("   === DFU file: %s\n", dfuFile)
	}
}

// appendTLVs handles the exact struct packing required by MCUboot
func appendTLVs(img *bytes.Buffer, keyHash []byte, imgHash []byte, sig []byte) {
	binary.Write(img, binary.LittleEndian, TlvInfoMagic)
	// Size is dynamic because ECDSA ASN.1 signatures vary slightly in length (header + TLVs)
	binary.Write(img, binary.LittleEndian, uint16(80+len(sig)))

	// 1. Write SHA256 TLV (Type 0x10)
	binary.Write(img, binary.LittleEndian, TlvSha256)
	binary.Write(img, binary.LittleEndian, uint8(0))
	binary.Write(img, binary.LittleEndian, uint16(len(imgHash)))
	img.Write(imgHash)

	// 2. Write KeyHash TLV (Type 0x01)
	binary.Write(img, binary.LittleEndian, TlvKeyHash)
	binary.Write(img, binary.LittleEndian, uint8(0))
	binary.Write(img, binary.LittleEndian, uint16(len(keyHash)))
	img.Write(keyHash)

	// 3. Write ECDSA Signature TLV (Type 0x22)
	binary.Write(img, binary.LittleEndian, TlvEcdsa256)
	binary.Write(img, binary.LittleEndian, uint8(0))
	binary.Write(img, binary.LittleEndian, uint16(len(sig)))
	img.Write(sig)
}

func OutPathFromBin(binPath string) string {
	return strings.TrimSuffix(binPath, filepath.Ext(binPath)) + ".signed.bin"
}

func OutLoaderSignedPath() (string, bool) {
	cacheDir, err := os.UserCacheDir()
	var rv bool = true
	if err != nil {
		cli.Fatal("could not find cache directory: %v", err)
	}

	appCacheDir := filepath.Join(cacheDir, "arduino/firmwares")
	if err := os.MkdirAll(appCacheDir, 0755); err != nil {
		fmt.Println("[ERROR]:Failed to create app cache directory!")
		rv = false
	}
	return appCacheDir, rv
}

// AddSignedModifier inserts ".signed" into the file name, never returning
// the input path unmodified: "s.ino.bin-zsk.bin" -> "s.ino.signed.bin-zsk.bin",
// "y.bin" -> "y.signed.bin", "y" -> "y.signed".
func AddSignedModifier(fullPath string) string {
	dir := filepath.Dir(fullPath)
	fileName := filepath.Base(fullPath)

	var newFileName string
	if strings.Contains(fileName, ".ino.") {
		newFileName = strings.Replace(fileName, ".ino.", ".ino.signed.", 1)
	} else if i := strings.Index(fileName, "."); i > 0 {
		newFileName = fileName[:i] + ".signed" + fileName[i:]
	} else {
		newFileName = fileName + ".signed"
	}
	return filepath.Join(dir, newFileName)
}
