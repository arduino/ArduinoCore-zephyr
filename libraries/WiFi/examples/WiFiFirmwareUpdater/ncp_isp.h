/*
 * NCP bootrom ISP protocol (ST67W611M), as used by QConn_Flash_Cmd.
 */
#ifndef NCP_ISP_H_
#define NCP_ISP_H_

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

struct ncp_isp_io {
	void *ctx;
	int (*write)(void *ctx, const uint8_t *buf, size_t len);
	/* Read exactly len bytes. Returns 0, or a negative value on timeout/error. */
	int (*read)(void *ctx, uint8_t *buf, size_t len, uint32_t timeout_ms);
	int (*set_baud)(void *ctx, uint32_t baud);
	void (*delay_ms)(void *ctx, uint32_t ms);
};

struct ncp_isp_image {
	const char *name;
	uint32_t flash_addr;
	/* Bytes sent to the device: an XZ stream, or raw data when single_frame is set. */
	const uint8_t *data;
	size_t len;
	/* Send as one 0x31 frame instead of 0x3F chunks. */
	bool single_frame;
	/* Decompressed length and SHA-256 of the decompressed content, used for readSha. */
	uint32_t raw_len;
	const uint8_t *raw_sha256;
};

struct ncp_isp_session {
	const struct ncp_isp_image *images;
	size_t image_count;
	/* 84-byte flash parameter block sent before each image. */
	const uint8_t *flash_para;
	size_t flash_para_len;
	/* Six bytes from the 0x10 bootinfo reply (data bytes 12..17). */
	uint8_t chip_id[6];
};

/*
 * Runs the full flashing sequence: sync, bootinfo, baud change to 2 Mbaud,
 * JEDEC read, chip erase, then each image with readSha verification.
 * Returns 0 on success. On failure returns a negative errno and sets *step to a
 * static description of the failed stage.
 */
int ncp_isp_run(const struct ncp_isp_io *io, struct ncp_isp_session *s, const char **step);

#ifdef __cplusplus
}
#endif

#endif /* NCP_ISP_H_ */
