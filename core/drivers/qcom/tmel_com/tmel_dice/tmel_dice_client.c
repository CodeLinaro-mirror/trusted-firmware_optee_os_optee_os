// SPDX-License-Identifier: ISC
/*
 * Copyright (c) Qualcomm Technologies, Inc. and/or its subsidiaries.
 */

#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <tee_api_types.h>
#include <trace.h>

#include "tmel_dice_client.h"
#include "tmecom_client.h"
#include "tmemessages_uids.h"

#define TMEL_DICE_DMA_ALIGN		64

/* TME DICE uses 0x50CCE55 in place of 0. */
#define TMEL_DICE_STATUS_SUCCESS	0x50CCE55
#define TME_STATUS_INVALID_INPUT	2
#define TME_STATUS_UNKNOWN		0xFFFFFFFF

#define TME_DICE_CERT_BUF_SIZE		4096

static TEE_Result tmel_dice_status_to_tee_result(uint32_t tme_status)
{
	switch (tme_status) {
	case TMEL_DICE_STATUS_SUCCESS:
		return TEE_SUCCESS;
	case TME_STATUS_INVALID_INPUT:
		return TEE_ERROR_BAD_PARAMETERS;
	default:
		return TEE_ERROR_GENERIC;
	}
}

TEE_Result tmel_dice_get_bcc(uint8_t *cert_buffer, size_t cert_buf_size,
			     size_t *cert_len, uint32_t *cdi_key_slot)
{
	TEE_Result ret = TEE_ERROR_GENERIC;
	struct tmel_dice_get_bcc_rsp rsp = { };
	void *coh_buf = NULL;
	void *coh_orig = NULL;
	paddr_t coh_paddr = 0;
	size_t req_size;

	if (!cert_buffer || !cert_len || cert_buf_size == 0)
		return TEE_ERROR_BAD_PARAMETERS;

	coh_buf = tmecom_client_malloc_coherent(TME_DICE_CERT_BUF_SIZE,
						TMEL_DICE_DMA_ALIGN,
						&coh_orig, &coh_paddr);
	if (!coh_buf) {
		EMSG("Failed to allocate BCC coherent buffer");
		return TEE_ERROR_OUT_OF_MEMORY;
	}

	/* TME is 32-bit RISC-V; it cannot address a paddr above UINT32_MAX. */
	if (coh_paddr > UINT32_MAX) {
		EMSG("BCC coherent paddr 0x%lx exceeds 32-bit range",
		     (unsigned long)coh_paddr);
		ret = TEE_ERROR_GENERIC;
		goto cleanup;
	}

	/* Cap request at the internal DMA buffer; larger caller buf is fine. */
	req_size = cert_buf_size;
	if (req_size > TME_DICE_CERT_BUF_SIZE)
		req_size = TME_DICE_CERT_BUF_SIZE;

	memset(coh_buf, 0, TME_DICE_CERT_BUF_SIZE);

	rsp.status = TME_STATUS_UNKNOWN;
	rsp.bccCert.pData = (uint32_t)coh_paddr;
	rsp.bccCert.length = (uint32_t)req_size;

	ret = tmecom_client_send_message(TME_MSG_UID_BCC_GET_CERTIFICATE,
					 TME_MSG_UID_BCC_GET_CERTIFICATE_PARAM_ID, true,
					 TMECOM_DEFAULT_TIMEOUT, &rsp, sizeof(rsp),
					 NULL, NULL, NULL);
	if (ret != TEE_SUCCESS) {
		EMSG("TME get cert IPC failed: ret=0x%x status=0x%x",
		     ret, rsp.status);
		goto cleanup;
	}

	ret = tmel_dice_status_to_tee_result(rsp.status);
	if (ret != TEE_SUCCESS) {
		EMSG("TME get cert handler failed: status=0x%x", rsp.status);
		goto cleanup;
	}

	if (rsp.bccCert.lengthUsed > TME_DICE_CERT_BUF_SIZE) {
		EMSG("TME returned bogus cert length %u > internal buf %u",
		     rsp.bccCert.lengthUsed, TME_DICE_CERT_BUF_SIZE);
		ret = TEE_ERROR_GENERIC;
		goto cleanup;
	}

	if (rsp.bccCert.lengthUsed > cert_buf_size) {
		EMSG("Cert length %u exceeds buffer %zu",
		     rsp.bccCert.lengthUsed, cert_buf_size);
		*cert_len = rsp.bccCert.lengthUsed;
		ret = TEE_ERROR_SHORT_BUFFER;
		goto cleanup;
	}

	memcpy(cert_buffer, coh_buf, rsp.bccCert.lengthUsed);
	*cert_len = rsp.bccCert.lengthUsed;

	/* Slot id is TME-internal; only in-TEE callers receive it. */
	if (cdi_key_slot)
		*cdi_key_slot = rsp.cdiKeyIdSlot;

	ret = TEE_SUCCESS;

cleanup:
	tmecom_client_free_coherent(coh_buf, coh_orig, TME_DICE_CERT_BUF_SIZE);
	return ret;
}

TEE_Result tmel_dice_generate_bcc(void)
{
	TEE_Result ret = TEE_ERROR_GENERIC;
	struct tmel_dice_generate_bcc_msg msg = { };
	size_t msg_size = sizeof(struct tmel_dice_generate_bcc_msg);

	msg.status = TME_STATUS_UNKNOWN;

	ret = tmecom_client_send_message(TME_MSG_UID_BCC_GENERATE_CERTIFICATE,
					 TME_MSG_UID_BCC_GENERATE_CERTIFICATE_PARAM_ID,
					 true, TMECOM_DEFAULT_TIMEOUT, &msg, msg_size,
					 NULL, NULL, NULL);
	if (ret != TEE_SUCCESS) {
		EMSG("TME generate cert IPC failed: ret=0x%x status=0x%x",
		     ret, msg.status);
		return ret;
	}

	ret = tmel_dice_status_to_tee_result(msg.status);
	if (ret != TEE_SUCCESS)
		EMSG("TME generate cert handler failed: status=0x%x", msg.status);

	return ret;
}
