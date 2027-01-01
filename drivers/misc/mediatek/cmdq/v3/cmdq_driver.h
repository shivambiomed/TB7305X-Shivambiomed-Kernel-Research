/*
 * Copyright (C) 2015 MediaTek Inc.
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License version 2 as
 * published by the Free Software Foundation.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
 * GNU General Public License for more details.
 */

#ifndef __CMDQ_DRIVER_H__
#define __CMDQ_DRIVER_H__

#include <linux/kernel.h>
#include "cmdq_def.h"

struct cmdqUsageInfoStruct {
	uint32_t count[CMDQ_MAX_ENGINE_COUNT];	/* [OUT] current engine ref count */
};

struct cmdqJobStruct {
	struct cmdqCommandStruct command;	/* [IN] the job to perform */
	cmdqJobHandle_t hJob;	/* [OUT] handle to resulting job */
};

struct cmdqJobResultStruct {
	cmdqJobHandle_t hJob;	/* [IN]  Job handle from CMDQ_IOCTL_ASYNC_JOB_EXEC */
	uint64_t engineFlag;	/* [OUT] engine flag passed down originally */

	/* [IN/OUT] read register values, if any. */
	/* as input, the "count" field must represent */
	/* buffer space pointed by "regValues". */
	/* Upon return, CMDQ driver fills "count" with */
	/* actual requested register count. */
	/* However, if the input "count" is too small, */
	/* -ENOMEM is returned, and "count" is filled */
	/* with requested register count. */
	struct cmdqRegValueStruct regValue;

	struct cmdqReadAddressStruct readAddress;	/* [IN/OUT] physical address to read */
};

struct cmdqWriteAddressStruct {
	/* [IN] count of the writable buffer (unit is # of uint32_t, NOT in byte) */
	uint32_t count;

	/* [OUT] When Alloc, this is the resulting PA. It is guaranteed to be continuous. */
	/* [IN]  When Free, please pass returned address down to ioctl. */
	/*  */
	/* indeed param startPA should be UNSIGNED LONG type for 64 bit kernel. */
	/* Considering our plartform supports max 4GB RAM(upper-32bit don't care for SW) */
	/* and consistent common code interface, remain uint32_t type. */
	uint32_t startPA;
};

#define CMDQ_IOCTL_MAGIC_NUMBER 'x'

#define CMDQ_IOCTL_LOCK_MUTEX   _IOW(CMDQ_IOCTL_MAGIC_NUMBER, 1, int)
#define CMDQ_IOCTL_UNLOCK_MUTEX _IOR(CMDQ_IOCTL_MAGIC_NUMBER, 2, int)
#define CMDQ_IOCTL_EXEC_COMMAND _IOW(CMDQ_IOCTL_MAGIC_NUMBER, 3, struct cmdqCommandStruct)
#define CMDQ_IOCTL_QUERY_USAGE  _IOW(CMDQ_IOCTL_MAGIC_NUMBER, 4, struct cmdqUsageInfoStruct)

/*  */
/* Async operations */
/*  */
#define CMDQ_IOCTL_ASYNC_JOB_EXEC _IOW(CMDQ_IOCTL_MAGIC_NUMBER, 5, struct cmdqJobStruct)
#define CMDQ_IOCTL_ASYNC_JOB_WAIT_AND_CLOSE _IOR(CMDQ_IOCTL_MAGIC_NUMBER, 6, struct cmdqJobResultStruct)

#define CMDQ_IOCTL_ALLOC_WRITE_ADDRESS _IOW(CMDQ_IOCTL_MAGIC_NUMBER, 7, struct cmdqWriteAddressStruct)
#define CMDQ_IOCTL_FREE_WRITE_ADDRESS _IOW(CMDQ_IOCTL_MAGIC_NUMBER, 8, struct cmdqWriteAddressStruct)
#define CMDQ_IOCTL_READ_ADDRESS_VALUE _IOW(CMDQ_IOCTL_MAGIC_NUMBER, 9, struct cmdqReadAddressStruct)

/*  */
/* Chip capability query. output parameter is a bit field. */
/* Bit definition is CMDQ_CAP_BITS. */
/*  */
#define CMDQ_IOCTL_QUERY_CAP_BITS _IOW(CMDQ_IOCTL_MAGIC_NUMBER, 10, int)

/*  */
/* HW info. from DTS */
/*  */
#define CMDQ_IOCTL_QUERY_DTS _IOW(CMDQ_IOCTL_MAGIC_NUMBER, 11, struct cmdqDTSDataStruct)

/*  */
/* Notify MDP will use specified engine before really use. */
/* input int is same as EngineFlag. */
/*  */
#define CMDQ_IOCTL_NOTIFY_ENGINE _IOW(CMDQ_IOCTL_MAGIC_NUMBER, 12, uint64_t)

/* S000125 / CVE-2020-0069 compatible metadata-op MDP ioctls (nr 20..24) */
struct cmdq_meta_op {
	uint8_t op;
	uint8_t reserved;
	uint16_t subsys;
	uint16_t offset;
	uint16_t reserved2;
	uint32_t value;
	uint32_t mask;
};

struct cmdq_async_exec_struct {
	cmdqU32Ptr_t meta_ops;      /* +0x00 */
	uint32_t op_count;          /* +0x08 (number of 16-byte cmdq_meta_op entries) */
	uint32_t priority;          /* +0x0c */
	uint64_t engineFlag;        /* +0x10 */
	uint32_t reg_count;         /* +0x18 */
	uint32_t pad0;              /* +0x1c */
	cmdqU32Ptr_t reg_addrs;     /* +0x20 */
	uint64_t reserved_debug;    /* +0x28 */
	uint32_t prop_size;         /* +0x30 */
	uint32_t pad1;              /* +0x34 */
	cmdqU32Ptr_t prop_addr;     /* +0x38 */
	cmdqJobHandle_t hJob;       /* +0x40 [OUT] */
	uint8_t sec_data[0x100];    /* +0x48..+0x147 */
};

struct cmdq_async_wait_struct {
	cmdqJobHandle_t hJob;          /* +0x00 */
	uint32_t reg_count;            /* +0x08 */
	uint32_t pad0;                 /* +0x0c */
	cmdqU32Ptr_t reg_values;       /* +0x10 */
	uint32_t readback_count;       /* +0x18 */
	uint32_t pad1;                 /* +0x1c */
	cmdqU32Ptr_t readback_ids;     /* +0x20 */
	cmdqU32Ptr_t readback_values;  /* +0x28 */
};

struct cmdq_usage_info_v2 {
	uint32_t count[CMDQ_MAX_ENGINE_COUNT + 1];
};

#define CMDQ_IOCTL_QUERY_USAGE_V2       _IOW(CMDQ_IOCTL_MAGIC_NUMBER, 4, struct cmdq_usage_info_v2)
#define CMDQ_IOCTL_ASYNC_EXEC           _IOW(CMDQ_IOCTL_MAGIC_NUMBER, 20, struct cmdq_async_exec_struct)
#define CMDQ_IOCTL_ASYNC_WAIT           _IOR(CMDQ_IOCTL_MAGIC_NUMBER, 21, struct cmdq_async_wait_struct)
#define CMDQ_IOCTL_ALLOC_READBACK_SLOTS _IOW(CMDQ_IOCTL_MAGIC_NUMBER, 22, struct cmdqWriteAddressStruct)
#define CMDQ_IOCTL_FREE_READBACK_SLOTS  _IOW(CMDQ_IOCTL_MAGIC_NUMBER, 23, struct cmdqWriteAddressStruct)
#define CMDQ_IOCTL_READ_READBACK_SLOTS  _IOW(CMDQ_IOCTL_MAGIC_NUMBER, 24, struct cmdqReadAddressStruct)

#endif				/* __CMDQ_DRIVER_H__ */
