
// SPDX-License-Identifier: ISC
/*
 * Copyright (c) Qualcomm Technologies, Inc. and/or its subsidiaries.
 */

#ifndef __PTA_DICE_H
#define __PTA_DICE_H

/*
 * DICE PTA - DICE-derived services backed by TME.
 * UUID: {916857bf-9754-4aea-908f-930aa736c42e}
 */
#define PTA_DICE_UUID \
	{ 0x916857bf, 0x9754, 0x4aea, \
		{ 0x90, 0x8f, 0x93, 0x0a, 0xa7, 0x36, 0xc4, 0x2e } }

/*
 * Get BCC (Boot Certificate Chain) from TME.
 * The PTA internally issues a BCC generate before returning the cert.
 *
 * [out] params[0].memref.buffer   BCC certificate bytes
 * [in]  params[0].memref.size     Buffer capacity in bytes
 * [out] params[0].memref.size     Number of cert bytes written on success
 */
#define PTA_CMD_DICE_GET_BCC		0

#endif /* __PTA_DICE_H */
