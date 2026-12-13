/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Minimal single-image stubs replacing AmpJack hot-reload handover.h inside AnyLink 360 */
#ifndef AJ_HANDOVER_H
#define AJ_HANDOVER_H

#include "../core/compat.h"
#include "detour.h"

#define XW_HO_MAGIC   0x5857484Fu
#define XW_HO_VERSION 1u
#define XW_HO_PORTS   4
#define XW_TRACE_MAGIC 0x58575452u
#define XW_TRACE_RING  16

enum { HO_STARTING = 1, HO_RUNNING, HO_RELEASING, HO_RELEASED, HO_IDLE };
#define HO_PF_HEADSET 1u
#define HO_PF_READY   2u
#define HO_PF_MUTED   4u

struct xw_ho_port {
    volatile u32 node;
    u32 driver;
    u32 vid, pid;
    u32 ep_in, ep_out, max_in, max_out, interval_in, interval_out;
    u32 h_in, h_out, h_ctrl;
    u32 aud_ep_in, aud_ep_out, aud_max_in, aud_max_out, aud_desc;
    u32 flags;
    u32 in_entry;
    volatile u32 in_busy;
    volatile u32 in_fwd;
    u32 hs_fmt;
    u32 reserved[3];
};

struct xw_handover {
    u32 magic, version, size;
    volatile u32 state;
    u32 slot;
    volatile u32 cmd_gate;
    volatile u32 trace;
    volatile u32 trace_n;
    u32 trace_ring;
    u32 detours;
    u32 title;
    u32 in_double;
};

struct xw_trace {
    u32 magic, version, entries;
};

#endif /* AJ_HANDOVER_H */
