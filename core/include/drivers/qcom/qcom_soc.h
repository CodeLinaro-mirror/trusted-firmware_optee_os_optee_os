/* SPDX-License-Identifier: ISC */
/*
 * Copyright (c) Qualcomm Technologies, Inc. and/or its subsidiaries.
 */

#ifndef __DRIVERS_QCOM_SOC_H
#define __DRIVERS_QCOM_SOC_H

#include <stdint.h>
#include <tee_api_types.h>

/*
 * Read TCSR_SOC_HW_VERSION as (major << 8) | minor, e.g. 0x0102 for 1.2.
 * Returns TEE_ERROR_NOT_SUPPORTED if the SoC does not define the register.
 */
TEE_Result qcom_get_soc_hw_version(uint32_t *version);

#endif /* __DRIVERS_QCOM_SOC_H */
