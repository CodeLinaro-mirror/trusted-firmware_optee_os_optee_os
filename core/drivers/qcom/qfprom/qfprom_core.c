// SPDX-License-Identifier: ISC
/*
 * Copyright (c) Qualcomm Technologies, Inc. and/or its subsidiaries.
 */

#include <drivers/qcom/qcom_soc.h>
#include <drivers/qcom/qfprom.h>
#include <initcall.h>
#include <kernel/cache_helpers.h>
#include <qfprom_target.h>
#include <tee_api.h>
#include <tmecom_client.h>
#include <tmel_auth/tmel_auth.h>
#include <tmel_fuse/tmefuse_client.h>
#include <trace.h>

/* OEM MRC state vector layout: activation bits, then revocation bits */
struct tme_oem_mrc_layout {
	uint32_t act_bits;
	uint32_t act_mask;
	uint32_t rev_mask;
};

/* Read a row from QFPROM */
TEE_Result qfprom_read_row(uint32_t row_address, bool corrected,
			   uint32_t *lsb_val, uint32_t *msb_val)
{
	TEE_Result res = TEE_SUCCESS;
	struct tme_fuse_payload *fuse = NULL;
	void *fuse_orig_addr = NULL;
	paddr_t fuse_phys_addr = 0;

	if (!lsb_val || !msb_val)
		return TEE_ERROR_BAD_PARAMETERS;

	fuse = tmecom_client_malloc_coherent(sizeof(*fuse), 64,
					     &fuse_orig_addr, &fuse_phys_addr);
	if (!fuse) {
		EMSG("Failed to allocate coherent memory for fuse read");
		return TEE_ERROR_OUT_OF_MEMORY;
	}

	fuse->fuse_addr = row_address;
	if (corrected)
		fuse->fuse_addr |= QFPROM_CORR_ADDR_OFFSET;

	res = tmel_fuse_read_multiple_rows(fuse, sizeof(*fuse));
	if (res == TEE_SUCCESS) {
		*lsb_val = fuse->lsb_val;
		*msb_val = fuse->msb_val;
	} else {
		EMSG("Failed to read fuse at address 0x%08x: %#"PRIx32,
		     row_address, res);
	}

	tmecom_client_free_coherent(fuse, fuse_orig_addr, sizeof(*fuse));

	return res;
}

/* Write a row to QFPROM */
TEE_Result qfprom_write_row(uint32_t row_address, uint32_t lsb_val,
			    uint32_t msb_val)
{
	TEE_Result res = TEE_SUCCESS;
	struct tme_fuse_payload *fuse = NULL;
	void *fuse_orig_addr = NULL;
	paddr_t fuse_phys_addr = 0;

	fuse = tmecom_client_malloc_coherent(sizeof(*fuse), 64,
					     &fuse_orig_addr, &fuse_phys_addr);
	if (!fuse) {
		EMSG("Failed to allocate coherent memory for fuse write");
		return TEE_ERROR_OUT_OF_MEMORY;
	}

	fuse->fuse_addr = row_address;
	fuse->lsb_val = lsb_val;
	fuse->msb_val = msb_val;

	res = tmel_fuse_write_row(fuse, sizeof(*fuse));

	if (res != TEE_SUCCESS)
		EMSG("Failed to write fuse at address 0x%08x: %#"PRIx32,
		     row_address, res);

	tmecom_client_free_coherent(fuse, fuse_orig_addr, sizeof(*fuse));

	return res;
}

/* Write multiple rows to QFPROM */
TEE_Result qfprom_write_multiple_rows(struct tme_fuse_payload *fuse_rows,
				      uint32_t num_rows)
{
	TEE_Result res = TEE_SUCCESS;
	struct tme_fuse_payload *fuse = NULL;
	void *fuse_orig_addr = NULL;
	paddr_t fuse_phys_addr = 0;
	uint32_t i = 0;
	size_t alloc_size = 0;

	if (!fuse_rows || !num_rows)
		return TEE_ERROR_BAD_PARAMETERS;

	alloc_size = num_rows * sizeof(struct tme_fuse_payload);

	fuse = tmecom_client_malloc_coherent(alloc_size, 64,
					     &fuse_orig_addr, &fuse_phys_addr);
	if (!fuse) {
		EMSG("Failed to allocate coherent memory for multiple write");
		return TEE_ERROR_OUT_OF_MEMORY;
	}

	for (i = 0; i < num_rows; i++) {
		fuse[i].fuse_addr = fuse_rows[i].fuse_addr;
		fuse[i].lsb_val = fuse_rows[i].lsb_val;
		fuse[i].msb_val = fuse_rows[i].msb_val;
	}

	res = tmel_fuse_write_multiple_rows(fuse, num_rows);

	if (res != TEE_SUCCESS)
		EMSG("Failed to write multiple fuses: %#"PRIx32, res);

	tmecom_client_free_coherent(fuse, fuse_orig_addr, alloc_size);

	return res;
}

#if defined(CFG_QCOM_TME_OEM_MRC_SOC_HW_VERSION)
/* Use the 8-bit vectors on SoC revisions that widened the MRC fuse row */
static TEE_Result get_tme_oem_mrc_layout(struct tme_oem_mrc_layout *layout)
{
	TEE_Result res = TEE_SUCCESS;
	uint32_t version = 0;

	res = qcom_get_soc_hw_version(&version);
	if (res != TEE_SUCCESS)
		return res;

	DMSG("SoC HW version %#"PRIx32, version);
	if (version < CFG_QCOM_TME_OEM_MRC_SOC_HW_VERSION)
		return TEE_SUCCESS;

	layout->act_bits = TME_OEM_MRC_8BIT_ACTIVATION_VECTOR_BITS;
	layout->act_mask = TME_OEM_MRC_8BIT_ACTIVATION_VECTOR_MASK;
	layout->rev_mask = TME_OEM_MRC_8BIT_REVOCATION_VECTOR_MASK;

	return TEE_SUCCESS;
}
#else
static TEE_Result
get_tme_oem_mrc_layout(struct tme_oem_mrc_layout *layout __unused)
{
	return TEE_SUCCESS;
}
#endif

/* Write TME OEM MRC state vector fuse */
TEE_Result qfprom_write_tme_oem_mrc(uint32_t *row_data)
{
	struct tme_oem_mrc_layout layout = {
		.act_bits = TME_OEM_MRC_ACTIVATION_VECTOR_BITS,
		.act_mask = TME_OEM_MRC_ACTIVATION_VECTOR_MASK,
		.rev_mask = TME_OEM_MRC_REVOCATION_VECTOR_MASK,
	};
	TEE_Result res = TEE_SUCCESS;
	uint32_t act_vector = 0;
	uint32_t rev_vector = 0;

	if (!row_data) {
		EMSG("Invalid row_data pointer");
		return TEE_ERROR_BAD_PARAMETERS;
	}

	res = get_tme_oem_mrc_layout(&layout);
	if (res != TEE_SUCCESS)
		return res;

	/* Extract activation and revocation vectors from row data */
	act_vector = row_data[0] & layout.act_mask;
	rev_vector = (row_data[0] >> layout.act_bits) & layout.rev_mask;

	/* Fold the hybrid PQC bits into the activation vector's top bits */
	act_vector |= (row_data[1] & TME_OEM_MRC_HYBRID_STATE_VECTOR_MASK) <<
		      TME_OEM_MRC_ACTIVATION_HYBRID_SHIFT;

	res = tmel_oem_mrc_state_update(act_vector, rev_vector);
	if (res != TEE_SUCCESS) {
		EMSG("TME MRC state update failed: %#"PRIx32, res);
		return res;
	}

	return TEE_SUCCESS;
}
