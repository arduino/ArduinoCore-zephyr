/*
 * Copyright (c) 2026 RAKwireless Technology Limited
 * SPDX-License-Identifier: Apache-2.0
 */

package main

import (
	"bytes"
	"encoding/base64"
	"encoding/binary"
	"encoding/hex"
	"errors"
	"flag"
	"fmt"
	"os"
	"strconv"
	"strings"
	"syscall"
	"time"

	"github.com/arduino/ArduinoCore-zephyr/tools/lib/cli"
	"github.com/fxamacker/cbor/v2"
	"go.bug.st/serial"
)

const (
	opRead  = 0
	opWrite = 2

	groupOS    = 0
	groupImage = 1

	idReset       = 5
	idImageState  = 0
	idImageUpload = 1

	// Base64 characters per line, so that a line fits in MCUboot's 128-byte
	// line buffer together with its 2-byte marker and the newline.
	lineChars = 124
)

type response struct {
	Rc     int `cbor:"rc"`
	Off    int `cbor:"off"`
	Images []struct {
		Image     int    `cbor:"image"`
		Slot      int    `cbor:"slot"`
		Version   string `cbor:"version"`
		Hash      []byte `cbor:"hash"`
		Bootable  bool   `cbor:"bootable"`
		Pending   bool   `cbor:"pending"`
		Confirmed bool   `cbor:"confirmed"`
		Active    bool   `cbor:"active"`
		Permanent bool   `cbor:"permanent"`
	} `cbor:"images"`
}

type uploadRequest struct {
	Image int    `cbor:"image,omitempty"`
	Data  []byte `cbor:"data"`
	Len   int    `cbor:"len,omitempty"`
	Off   int    `cbor:"off"`
}

type device struct {
	port    serial.Port
	mtu     int
	timeout time.Duration
	seq     uint8
	rx      []byte
}

func main() {
	cli.Init("mcuboot-serial")
	connType := flag.String("conntype", "serial", "connection type, only serial is supported")
	connString := flag.String("connstring", "", "dev=PORT[,baud=N][,mtu=N][,usb=VID:PID]")
	timeout := flag.Float64("timeout", 10, "seconds to wait for the port and for each response")
	flag.Usage = func() {
		fmt.Fprintln(os.Stderr, "Usage: mcuboot-serial"+
			" --connstring dev=PORT[,baud=N][,mtu=N][,usb=VID:PID] [--timeout S] COMMAND")
		fmt.Fprintln(os.Stderr, "Commands: image list | image upload [-n IMAGE] FILE | reset")
		flag.PrintDefaults()
	}
	cli.ParseFlags()
	if *connType != "serial" {
		cli.Fatal("unsupported connection type %q", *connType)
	}

	args := flag.Args()
	cmd := strings.Join(args[:min(2, len(args))], " ")
	if cmd != "image list" && cmd != "image upload" && cmd != "reset" {
		flag.Usage()
		os.Exit(1)
	}

	var image int
	var file string
	if cmd == "image upload" {
		fs := flag.NewFlagSet("image upload", flag.ContinueOnError)
		fs.IntVar(&image, "n", 0, "image number")
		if err := fs.Parse(args[2:]); err != nil || fs.NArg() != 1 {
			cli.Fatal("usage: image upload [-n IMAGE] FILE")
		}
		file = fs.Arg(0)
	}

	dev, err := open(*connString, time.Duration(*timeout*float64(time.Second)))
	if err != nil {
		cli.Fatal("%v", err)
	}
	defer dev.port.Close()

	switch cmd {
	case "image list":
		err = dev.list()
	case "image upload":
		err = dev.upload(image, file)
	case "reset":
		_, err = dev.request(opWrite, groupOS, idReset, map[string]any{})
		if err == nil {
			fmt.Println("Done")
		}
	}
	if err != nil {
		cli.Fatal("%v", err)
	}
}

func open(connString string, timeout time.Duration) (*device, error) {
	var name, usb string
	mode := &serial.Mode{BaudRate: 115200}
	d := &device{mtu: 512, timeout: timeout}
	for _, kv := range strings.Split(connString, ",") {
		k, v, _ := strings.Cut(kv, "=")
		var err error
		switch k {
		case "dev":
			name = v
		case "baud":
			mode.BaudRate, err = strconv.Atoi(v)
		case "mtu":
			d.mtu, err = strconv.Atoi(v)
		case "usb":
			usb, err = parseUSBID(v)
		default:
			err = fmt.Errorf("unknown key")
		}
		if err != nil {
			return nil, fmt.Errorf("invalid connstring %q: %s: %v", connString, k, err)
		}
	}
	if name == "" && usb == "" {
		return nil, fmt.Errorf("connstring needs dev= or usb=")
	}

	deadline := time.Now().Add(timeout)
	for {
		port, err := findPort(name, usb)
		if err == nil {
			if d.port, err = serial.Open(port, mode); err != nil {
				err = fmt.Errorf("%s: %v", port, err)
			}
		}
		if err == nil {
			return d, d.port.ResetInputBuffer()
		}
		if time.Now().After(deadline) {
			return nil, err
		}
		time.Sleep(100 * time.Millisecond)
	}
}

// parseUSBID turns "0x1209:0x0004" or "1209:0004" into "1209:0004".
func parseUSBID(s string) (string, error) {
	vid, pid, _ := strings.Cut(s, ":")
	v, err := strconv.ParseUint(strings.TrimPrefix(strings.ToLower(vid), "0x"), 16, 16)
	if err != nil {
		return "", err
	}
	p, err := strconv.ParseUint(strings.TrimPrefix(strings.ToLower(pid), "0x"), 16, 16)
	if err != nil {
		return "", err
	}
	return fmt.Sprintf("%04X:%04X", v, p), nil
}

func (d *device) list() error {
	rsp, err := d.request(opRead, groupImage, idImageState, map[string]any{})
	if err != nil {
		return err
	}
	fmt.Println("Images:")
	for _, img := range rsp.Images {
		var flags []string
		for _, f := range []struct {
			set  bool
			name string
		}{
			{img.Active, "active"},
			{img.Confirmed, "confirmed"},
			{img.Pending, "pending"},
			{img.Permanent, "permanent"},
		} {
			if f.set {
				flags = append(flags, f.name)
			}
		}
		hash := "Unavailable"
		if len(img.Hash) > 0 {
			hash = hex.EncodeToString(img.Hash)
		}
		fmt.Printf(" image=%d slot=%d\n", img.Image, img.Slot)
		fmt.Printf("    version: %s\n", img.Version)
		fmt.Printf("    bootable: %t\n", img.Bootable)
		fmt.Printf("    flags: %s\n", strings.Join(flags, " "))
		fmt.Printf("    hash: %s\n", hash)
	}
	return nil
}

func (d *device) upload(image int, file string) error {
	data, err := os.ReadFile(file)
	if err != nil {
		return err
	}
	if len(data) == 0 {
		return fmt.Errorf("%s is empty", file)
	}

	for off := 0; off < len(data); {
		req := uploadRequest{Image: image, Data: []byte{}, Off: off}
		if off == 0 {
			req.Len = len(data)
		}
		empty, err := cbor.Marshal(req)
		if err != nil {
			return err
		}
		// Frame length, header and CRC, plus 2 bytes for the longer data
		// length once the chunk is added.
		n := min(d.mtu-2-8-2-len(empty)-2, len(data)-off)
		if n <= 0 {
			return fmt.Errorf("mtu %d is too small", d.mtu)
		}
		req.Data = data[off : off+n]

		rsp, err := d.request(opWrite, groupImage, idImageUpload, req)
		if err != nil {
			fmt.Println()
			return err
		}
		if rsp.Off <= off || rsp.Off > len(data) {
			fmt.Println()
			return fmt.Errorf("unexpected offset %d after %d", rsp.Off, off)
		}
		off = rsp.Off
		fmt.Printf("\r%d / %d bytes (%d%%)", off, len(data), off*100/len(data))
	}
	fmt.Println("\nDone")
	return nil
}

// request sends one SMP request in MCUboot's serial framing and returns
// the response, or an error for a nonzero rc.
func (d *device) request(op uint8, group uint16, id uint8, body any) (*response, error) {
	payload, err := cbor.Marshal(body)
	if err != nil {
		return nil, err
	}
	d.seq++
	pkt := []byte{op, 0, 0, 0, 0, 0, d.seq, id}
	binary.BigEndian.PutUint16(pkt[2:], uint16(len(payload)))
	binary.BigEndian.PutUint16(pkt[4:], group)
	pkt = append(pkt, payload...)
	pkt = binary.BigEndian.AppendUint16(pkt, crc16(pkt))
	frame := binary.BigEndian.AppendUint16(nil, uint16(len(pkt)))
	enc := base64.StdEncoding.EncodeToString(append(frame, pkt...))

	var out []byte
	for i := 0; i < len(enc); i += lineChars {
		if i == 0 {
			out = append(out, 6, 9)
		} else {
			out = append(out, 4, 20)
		}
		out = append(out, enc[i:min(i+lineChars, len(enc))]...)
		out = append(out, '\n')
	}
	for len(out) > 0 {
		n, err := d.port.Write(out)
		if err != nil && !errors.Is(err, syscall.EINTR) {
			return nil, err
		}
		out = out[n:]
	}

	deadline := time.Now().Add(d.timeout)
	for {
		pkt, err := d.readPacket(deadline)
		if err != nil {
			return nil, err
		}
		if pkt[0] != op+1 || pkt[6] != d.seq {
			continue
		}
		var rsp response
		if err := cbor.Unmarshal(pkt[8:len(pkt)-2], &rsp); err != nil {
			return nil, fmt.Errorf("invalid response: %v", err)
		}
		if rsp.Rc != 0 {
			return nil, fmt.Errorf("device returned rc=%d", rsp.Rc)
		}
		return &rsp, nil
	}
}

// readPacket returns the next SMP packet with a valid CRC, header first
// and CRC last.
func (d *device) readPacket(deadline time.Time) ([]byte, error) {
	var frame []byte
	for {
		line, err := d.readLine(deadline)
		if err != nil {
			return nil, err
		}
		if len(line) < 2 {
			continue
		}
		switch {
		case line[0] == 6 && line[1] == 9:
			frame = []byte{}
		case line[0] == 4 && line[1] == 20 && frame != nil:
		default:
			continue
		}
		dec, err := base64.StdEncoding.DecodeString(string(bytes.TrimRight(line[2:], "\r")))
		if err != nil {
			frame = nil
			continue
		}
		frame = append(frame, dec...)
		if len(frame) < 2 || len(frame)-2 < int(binary.BigEndian.Uint16(frame)) {
			continue
		}
		pkt := frame[2:]
		frame = nil
		if len(pkt) >= 10 && crc16(pkt) == 0 {
			return pkt, nil
		}
	}
}

func (d *device) readLine(deadline time.Time) ([]byte, error) {
	buf := make([]byte, 1024)
	for {
		if i := bytes.IndexByte(d.rx, '\n'); i >= 0 {
			line := d.rx[:i]
			d.rx = d.rx[i+1:]
			return line, nil
		}
		left := time.Until(deadline)
		if left <= 0 {
			return nil, fmt.Errorf("no response from the device in %v", d.timeout)
		}
		if err := d.port.SetReadTimeout(left); err != nil {
			return nil, err
		}
		n, err := d.port.Read(buf)
		if err != nil {
			return nil, err
		}
		d.rx = append(d.rx, buf[:n]...)
	}
}

// crc16 is CRC-16/XMODEM, as crc16_itu_t() in Zephyr.
func crc16(data []byte) uint16 {
	var crc uint16
	for _, b := range data {
		crc ^= uint16(b) << 8
		for range 8 {
			if crc&0x8000 != 0 {
				crc = crc<<1 ^ 0x1021
			} else {
				crc <<= 1
			}
		}
	}
	return crc
}
