#include "ncp_isp.h"

#include <errno.h>
#include <string.h>

#define CMD_BOOTINFO 0x10
#define CMD_UNKNOWN_23 0x23 /* sent with checksum 0 */
#define CMD_SET_BAUD 0x22
#define CMD_FLASH_CFG 0x3B
#define CMD_JEDEC 0x36
#define CMD_ERASE 0x3C
#define CMD_WRITE_CHUNK 0x3F
#define CMD_WRITE_RAW 0x31
#define CMD_UNKNOWN_3A 0x3A
#define CMD_UNKNOWN_60 0x60
#define CMD_READ_SHA 0x3E
#define CMD_UNKNOWN_61 0x61

#define SYNC_BYTE 0x55
#define SYNC_LEN 300
#define SYNC_ATTEMPTS 10
#define SYNC_TIMEOUT_MS 200
#define POST_SYNC_DELAY_MS 500
#define CHUNK_MAX 2048
#define REPLY_TIMEOUT_MS 5000
#define ISP_BAUD_FAST 2000000

static const uint8_t flash_cfg_header[] = {0x08, 0x41, 0x01, 0x01};

static void put_le32(uint8_t *p, uint32_t v)
{
	p[0] = v & 0xff;
	p[1] = (v >> 8) & 0xff;
	p[2] = (v >> 16) & 0xff;
	p[3] = (v >> 24) & 0xff;
}

static int send_frame(const struct ncp_isp_io *io, uint8_t cmd, const uint8_t *a, size_t na,
		      const uint8_t *b, size_t nb)
{
	size_t len = na + nb;
	uint32_t sum = 0;
	uint8_t hdr[4];

	if (len > 0xffff) {
		return -EINVAL;
	}
	for (size_t i = 0; i < na; i++) {
		sum += a[i];
	}
	for (size_t i = 0; i < nb; i++) {
		sum += b[i];
	}

	hdr[0] = cmd;
	hdr[1] = (cmd == CMD_UNKNOWN_23) ? 0 : (uint8_t)((len & 0xff) + (len >> 8) + sum);
	hdr[2] = len & 0xff;
	hdr[3] = len >> 8;

	io->write(io->ctx, hdr, sizeof(hdr));
	if (na) {
		io->write(io->ctx, a, na);
	}
	if (nb) {
		io->write(io->ctx, b, nb);
	}
	return 0;
}

static int recv_ok(const struct ncp_isp_io *io)
{
	uint8_t r[2];

	if (io->read(io->ctx, r, sizeof(r), REPLY_TIMEOUT_MS) != 0) {
		return -ETIMEDOUT;
	}
	return (r[0] == 'O' && r[1] == 'K') ? 0 : -EPROTO;
}

static int cmd_ack(const struct ncp_isp_io *io, uint8_t cmd, const uint8_t *a, size_t na,
		   const uint8_t *b, size_t nb)
{
	int err = send_frame(io, cmd, a, na, b, nb);

	return err ? err : recv_ok(io);
}

static int cmd_data(const struct ncp_isp_io *io, uint8_t cmd, const uint8_t *a, size_t na,
		    uint8_t *out, size_t cap, size_t *out_len)
{
	uint8_t l[2];
	size_t len;
	int err = send_frame(io, cmd, a, na, NULL, 0);

	if (err) {
		return err;
	}
	err = recv_ok(io);
	if (err) {
		return err;
	}
	if (io->read(io->ctx, l, sizeof(l), REPLY_TIMEOUT_MS) != 0) {
		return -ETIMEDOUT;
	}
	len = l[0] | (l[1] << 8);
	if (len > cap) {
		return -EMSGSIZE;
	}
	if (len && io->read(io->ctx, out, len, REPLY_TIMEOUT_MS) != 0) {
		return -ETIMEDOUT;
	}
	*out_len = len;
	return 0;
}

/* Send the 0x55 preamble and scan for "OK", ignoring any boot noise before it. */
static int sync_isp(const struct ncp_isp_io *io)
{
	uint8_t sync[SYNC_LEN];

	memset(sync, SYNC_BYTE, sizeof(sync));
	for (int attempt = 0; attempt < SYNC_ATTEMPTS; attempt++) {
		uint8_t prev = 0, c;

		io->write(io->ctx, sync, sizeof(sync));
		while (io->read(io->ctx, &c, 1, SYNC_TIMEOUT_MS) == 0) {
			if (prev == 'O' && c == 'K') {
				return 0;
			}
			prev = c;
		}
	}
	return -ETIMEDOUT;
}

static int flash_image(const struct ncp_isp_io *io, const struct ncp_isp_session *s,
		       const struct ncp_isp_image *img)
{
	uint8_t addr[4];
	uint8_t reply[32];
	uint8_t readsha[8];
	size_t n;
	int err;

	err = cmd_ack(io, CMD_FLASH_CFG, flash_cfg_header, sizeof(flash_cfg_header), s->flash_para,
		      s->flash_para_len);
	if (err) {
		return err;
	}

	if (img->single_frame) {
		if (img->len > 0xffff - 4) {
			return -EINVAL;
		}
		put_le32(addr, img->flash_addr);
		err = cmd_ack(io, CMD_WRITE_RAW, addr, sizeof(addr), img->data, img->len);
		if (err) {
			return err;
		}
	} else {
		for (size_t off = 0; off < img->len; off += CHUNK_MAX) {
			size_t n_chunk = img->len - off < CHUNK_MAX ? img->len - off : CHUNK_MAX;
			uint32_t a = img->flash_addr + off;

			if (off == 0) {
				a |= 0x80000000u;
			}
			put_le32(addr, a);
			err = cmd_ack(io, CMD_WRITE_CHUNK, addr, sizeof(addr), img->data + off, n_chunk);
			if (err) {
				return err;
			}
		}
	}

	err = cmd_ack(io, CMD_UNKNOWN_3A, NULL, 0, NULL, 0);
	if (err) {
		return err;
	}
	err = cmd_ack(io, CMD_UNKNOWN_60, NULL, 0, NULL, 0);
	if (err) {
		return err;
	}

	put_le32(readsha, img->flash_addr);
	put_le32(readsha + 4, img->raw_len);
	err = cmd_data(io, CMD_READ_SHA, readsha, sizeof(readsha), reply, sizeof(reply), &n);
	if (err) {
		return err;
	}
	if (n != 32 || memcmp(reply, img->raw_sha256, 32) != 0) {
		return -EBADMSG;
	}

	return cmd_ack(io, CMD_UNKNOWN_61, NULL, 0, NULL, 0);
}

int ncp_isp_run(const struct ncp_isp_io *io, struct ncp_isp_session *s, const char **step)
{
	static const uint8_t cmd23_payload[] = {0x10, 0x27, 0x00, 0x00};
	static const uint8_t baud_payload[] = {0x01, 0x00, 0x00, 0x00, 0x80, 0x84, 0x1e, 0x00};
	uint8_t reply[32];
	size_t n;
	int err;

	*step = "sync";
	err = sync_isp(io);
	if (err) {
		return err;
	}
	/* QConn_Flash waits ~500 ms after the handshake; the bootrom drops commands sent earlier. */
	io->delay_ms(io->ctx, POST_SYNC_DELAY_MS);

	*step = "bootinfo";
	err = cmd_data(io, CMD_BOOTINFO, NULL, 0, reply, sizeof(reply), &n);
	if (err) {
		return err;
	}
	if (n != 28) {
		return -EPROTO;
	}
	memcpy(s->chip_id, reply + 12, sizeof(s->chip_id));

	*step = "cmd 0x23";
	err = cmd_ack(io, CMD_UNKNOWN_23, cmd23_payload, sizeof(cmd23_payload), NULL, 0);
	if (err) {
		return err;
	}

	*step = "set baud";
	err = cmd_ack(io, CMD_SET_BAUD, baud_payload, sizeof(baud_payload), NULL, 0);
	if (err) {
		return err;
	}
	io->delay_ms(io->ctx, 100);
	err = io->set_baud(io->ctx, ISP_BAUD_FAST);
	if (err) {
		return err;
	}

	*step = "jedec";
	err = cmd_ack(io, CMD_FLASH_CFG, flash_cfg_header, sizeof(flash_cfg_header), NULL, 0);
	if (err) {
		return err;
	}
	err = cmd_data(io, CMD_JEDEC, NULL, 0, reply, sizeof(reply), &n);
	if (err) {
		return err;
	}

	*step = "erase";
	err = cmd_ack(io, CMD_ERASE, NULL, 0, NULL, 0);
	if (err) {
		return err;
	}

	for (size_t i = 0; i < s->image_count; i++) {
		*step = s->images[i].name;
		err = flash_image(io, s, &s->images[i]);
		if (err) {
			return err;
		}
	}

	*step = "done";
	return 0;
}
