/*
 * SPDX-License-Identifier: ISC
 *
 * Copyright (c) Qualcomm Technologies, Inc. and/or its subsidiaries.
 */

#ifndef TMEL_DICE_CLIENT_H
#define TMEL_DICE_CLIENT_H

#include <stddef.h>
#include <stdint.h>
#include <tee_api_types.h>

/* TME is 32-bit RISC-V; pData is 4 bytes. __packed matches the wire layout. */
struct tmel_dice_cert_buffer {
	uint32_t pData;
	uint32_t length;
	uint32_t lengthUsed;
} __packed;

struct tmel_dice_get_bcc_rsp {
	uint32_t status;
	struct tmel_dice_cert_buffer bccCert;
	uint32_t cdiKeyIdSlot;
} __packed;

struct tmel_dice_generate_bcc_msg {
	uint32_t status;
} __packed;

/*
 * cdi_key_slot: optional, in-TEE only. Pass NULL from REE-facing paths.
 * On TEE_ERROR_SHORT_BUFFER, *cert_len is set to the required size.
 */
TEE_Result tmel_dice_get_bcc(uint8_t *cert_buffer, size_t cert_buf_size,
			     size_t *cert_len, uint32_t *cdi_key_slot);

TEE_Result tmel_dice_generate_bcc(void);

#endif /* TMEL_DICE_CLIENT_H */
