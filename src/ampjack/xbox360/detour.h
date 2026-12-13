/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Adapter header forwarding AmpJack detours to AnyLink 360's src/xbox_hooks.cpp */
#ifndef AJ_DETOUR_H
#define AJ_DETOUR_H

#include "../core/compat.h"

#define DETOUR_TRAMPOLINE_WORDS 32

struct detour {
    const char *name;
    u32 *target;
    u32 original[4];
    u32 *trampoline;
    volatile u32 *slot;
    u32 prev_hook;
    int adopted;
    void *aj_rec; /* opaque pointer to TrampolineHookRecord managed by ampjack_bridge.cpp */
};

static inline bool detour_known(const void *target) {
    (void)target;
    return false;
}

int detour_install(struct detour *d, const char *name, void *target, const void *hook);
void detour_remove(struct detour *d);
void aj_flush_ppc_cache(void *addr, u32 size);

#endif /* AJ_DETOUR_H */
