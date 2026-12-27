/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef _LINUX_MUNCH_SECURE_H
#define _LINUX_MUNCH_SECURE_H

#include <linux/types.h>

struct sg_table;

enum munch_vmid {
	MUNCH_HLOS = 3,
	MUNCH_BITSTREAM = 9,
	MUNCH_PIXEL = 10,
	MUNCH_NON_PIXEL = 11,
};

int hyp_assign_phys(phys_addr_t addr, u64 size, const int *src, int nsrc,
		    const int *dst, const int *perm, int ndst);
/* -EADDRNOTAVAIL means the entire backing allocation must be retained. */
int hyp_assign_table(struct sg_table *table, const int *src, int nsrc,
		     const int *dst, const int *perm, int ndst);

#endif
