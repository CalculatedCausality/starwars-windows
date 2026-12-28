/* SLES-02034, phantom.first-pack/big-battles. Reserve [0x80600000,
 * 0x807f0000) exclusively; level + both packet buffers must end below it.
 * Lists lose the high address byte when copied, so Expansion 1 is unsuitable.
 * Start a new session: legacy snapshots contain incompatible heap headers. */
#include "cpu_state.h"
#include "mod_plugins.h"
#include <stdlib.h>

#define BASE 0x80600000u
#define END  0x807f0000u
#define USED 1u
#define HEADER 4u

/* Each word-aligned block starts with its byte length including the header.
 * First fit, merging both neighbours on free. Walking from BASE also rejects
 * interior pointers without trusting bytes in the caller's payload. */
static int pool_init(CPUState *cpu) {
    (void)cpu;
    psx_mod_write_word(BASE, END - BASE);
    return 1;
}

static uint32_t block_at(uint32_t p) {
    uint32_t tag = psx_mod_read_word(p);
    uint32_t size = tag & ~USED;
    return size >= HEADER && !(size & 3u) && size <= END - p ? tag : 0;
}

static int pool_alloc(CPUState *cpu) {
    uint32_t bytes = cpu->gpr[4];
    cpu->gpr[2] = 0;
    if (bytes > END - BASE - HEADER) return 1;
    uint32_t need = HEADER + ((bytes + 3u) & ~3u);
    for (uint32_t p = BASE; p < END;) {
        uint32_t tag = block_at(p);
        if (!tag) break;
        if (!(tag & USED) && tag >= need) {
            if (tag > need) psx_mod_write_word(p + need, tag - need);
            psx_mod_write_word(p, need | USED);
            cpu->gpr[2] = p + HEADER;
            return 1;
        }
        p += tag & ~USED;
    }
    psx_mod_counter_add("phantom.pool.alloc_failed", 1);
    return 1;
}

static int pool_free(CPUState *cpu) {
    uint32_t ptr = cpu->gpr[4];
    if (!ptr) return 1;
    uint32_t prev_free = 0;
    for (uint32_t p = BASE; p < END && p < ptr;) {
        uint32_t tag = block_at(p);
        if (!tag) break;
        uint32_t next = p + (tag & ~USED);
        if (p + HEADER == ptr) {
            if (!(tag & USED)) break;
            if (next < END) {
                uint32_t right = block_at(next);
                if (!right) break;
                if (!(right & USED)) next += right;
            }
            uint32_t start = prev_free ? prev_free : p;
            psx_mod_write_word(start, next - start);
            return 1;
        }
        prev_free = (tag & USED) ? 0 : p;
        p = next;
    }
    psx_mod_counter_add("phantom.pool.invalid_free", 1);
    return 1;
}

/* Pre-hook: leave allocation, list initialization and timing to the guest.
 * Match return PC and element size so unrelated lists keep their capacities. */
static int list_capacity(CPUState *cpu) {
    if (cpu->gpr[31] == 0x80031084u && cpu->gpr[4] == 0x12cu)
        cpu->gpr[5] = 320;
    if (cpu->gpr[31] == 0x80029ed8u && cpu->gpr[4] == 0x88u)
        cpu->gpr[5] = 512;
    return 0;
}

PSX_MOD_CONSTRUCTOR(register_battle_pool) {
    /* Native memory management deliberately costs zero guest cycles.
     * A partial registration would mix incompatible heaps. */
    if (!psx_mod_register_function_override("phantom.pool:init", 0x80011ca8u, pool_init, NULL, 0, 0) ||
        !psx_mod_register_function_override("phantom.pool:alloc", 0x80011d00u, pool_alloc, NULL, 0, 0) ||
        !psx_mod_register_function_override("phantom.pool:free", 0x80011dc8u, pool_free, NULL, 0, 0) ||
        !psx_mod_register_function_override("phantom.pool:lists", 0x8004e3c0u, list_capacity, NULL, 0, 0))
        abort();
}
