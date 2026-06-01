// SPDX-License-Identifier: ISC
/*
 * Copyright (c) Qualcomm Technologies, Inc. and/or its subsidiaries.
 */

#include <kernel/pseudo_ta.h>
#include <pta_dice.h>
#include <string.h>
#include <trace.h>

#include "tmel_dice_client.h"

#define PTA_NAME "dice.pta"

static TEE_Result cmd_get_bcc(uint32_t param_types,
			      TEE_Param params[TEE_NUM_PARAMS])
{
	uint32_t exp_pt = TEE_PARAM_TYPES(TEE_PARAM_TYPE_MEMREF_OUTPUT,
					  TEE_PARAM_TYPE_NONE,
					  TEE_PARAM_TYPE_NONE,
					  TEE_PARAM_TYPE_NONE);
	TEE_Result res;
	size_t cert_len = 0;

	if (param_types != exp_pt) {
		EMSG("DICE: bad param_types 0x%x (exp 0x%x)",
		     param_types, exp_pt);
		return TEE_ERROR_BAD_PARAMETERS;
	}

	if (!params[0].memref.buffer || params[0].memref.size == 0) {
		EMSG("DICE: bad memref buf=%p size=%zu",
		     params[0].memref.buffer, params[0].memref.size);
		return TEE_ERROR_BAD_PARAMETERS;
	}

	/* TME requires generate before get; the cert isn't materialised otherwise. */
	res = tmel_dice_generate_bcc();
	if (res != TEE_SUCCESS) {
		EMSG("DICE: generate bcc failed 0x%x", res);
		return res;
	}

	res = tmel_dice_get_bcc(params[0].memref.buffer,
				params[0].memref.size,
				&cert_len, NULL);
	if (res != TEE_SUCCESS) {
		if (res == TEE_ERROR_SHORT_BUFFER)
			params[0].memref.size = cert_len;
		EMSG("DICE: get bcc failed 0x%x", res);
		return res;
	}

	params[0].memref.size = cert_len;

	IMSG("DICE: BCC retrieved from TME (%zu bytes)", cert_len);

	return TEE_SUCCESS;
}

static TEE_Result invoke_command(void *sess_ctx __unused, uint32_t cmd_id,
				 uint32_t param_types,
				 TEE_Param params[TEE_NUM_PARAMS])
{
	switch (cmd_id) {
	case PTA_CMD_DICE_GET_BCC:
		return cmd_get_bcc(param_types, params);
	default:
		return TEE_ERROR_NOT_IMPLEMENTED;
	}
}

pseudo_ta_register(.uuid = PTA_DICE_UUID,
		   .name = PTA_NAME,
		   .flags = PTA_DEFAULT_FLAGS | TA_FLAG_DEVICE_ENUM,
		   .invoke_command_entry_point = invoke_command);
