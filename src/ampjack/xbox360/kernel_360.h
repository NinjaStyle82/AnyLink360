/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef KERNEL_360_H
#define KERNEL_360_H

#include "../core/compat.h"

#define BARRIER() __lwsync()
#define HOOK
#define BODY

struct sig {
    u32 addr, n;
    const u32 *w;
};

static inline u32 sig_mismatch(const struct sig *s)
{
    const volatile u32 *c = (const volatile u32 *)s->addr;
    for (u32 k = 0; k < s->n; k++)
        if (c[k] != s->w[k])
            return s->addr + 4 * k;
    return 0;
}

#endif
