/* SLES-02034 only. In [recompiler], regenerate with:
 * mod_instruction_sites = ["0x80011198","0x80060F60","0x80011AB0","0x800639F0","0x80063A10"]
 * Select phantom.idle in the offline package. Keep a reference build without
 * these sites. The runtime verifies the full instruction and live RAM word.
 *
 * Skip repeated polls only on a taken back edge. Keep the branch, its delay
 * slot and normal IRQ delivery in generated code. Never enter the guest
 * from an instruction callback. SDK timeout counters count actual polls;
 * skipped polls do not spend the iteration budget (wall time may change).
 */
#include "cpu_state.h"
#include "interrupts.h"
#include "mod_plugins.h"
#include "psx_cycle_freeze.h"
#include "psx_cycles.h"
#include <stdlib.h>

extern uint32_t i_stat, i_mask;
extern int g_precise_mode, g_ls_mode;

static void idle_edge(CPUState *cpu, uint32_t pc) {
    const char *counter;
    uint32_t irq;
    int hardware_poll = 0;
    switch (pc & 0x1fffffffu) {
    case 0x11198: /* bnez v0,1117c: VSync(-1) - last < frame period */
        if (!cpu->gpr[2]) return;
        counter = "phantom.idle.frame";
        irq = 1u << IRQ_VBLANK;
        break;
    case 0x60f60: /* bnez v0,60f08: VBlank count < a0, after timeout check */
        if (!cpu->gpr[2]) return;
        counter = "phantom.idle.vsync";
        irq = 1u << IRQ_VBLANK;
        break;
    case 0x11ab0: /* bnez s0,11a84: DsReadSync; leave error/retry alone */
        if ((int32_t)cpu->gpr[16] <= 0) return;
        counter = "phantom.idle.cd";
        irq = 1u << IRQ_CDROM;
        break;
    case 0x639f0: /* bnez v0,639c8: DMA2_CHCR bit 24 busy */
    case 0x63a10: /* beqz v0,639c8: GPUSTAT bit 26 not ready */
        if ((cpu->gpr[2] != 0) != ((pc & 0x1fffffffu) == 0x639f0)) return;
        counter = "phantom.idle.draw";
        hardware_poll = 1;
        irq = 0;
        break;
    default:
        return;
    }
    if (!PSX_GCS_ACTIVE() || g_psx_guest_time_frozen || psx_in_device_service ||
        g_ls_replay_active || g_ls_mode || g_precise_mode || g_psx_call_bail ||
        psx_get_in_exception() || psx_defer_switch_pending()) return;
    if (irq && (!(i_mask & irq) || (cpu->cop0[12] & 0x401u) != 0x401u)) return;

    psx_devices_mmio_sync(); /* publish local and batched charges before sampling */
    if (i_stat & i_mask) return;
    uint32_t delta = psx_idle_cycles_to_next_observable_event();
    if (hardware_poll) {
        /* A masked DMA completion or GPU transition is visible through MMIO. */
        if (psx_next_service_cycle <= psx_cycle_count) return;
        uint64_t next = psx_next_service_cycle - psx_cycle_count;
        if (next < delta) delta = (uint32_t)next;
    }
    if (!delta || delta == UINT32_MAX) return;
    psx_mod_counter_add(counter, 1);
    psx_advance_cycles(delta);
}

PSX_MOD_CONSTRUCTOR(register_idle_wait) {
    static const uint32_t edges[][2] = {
        {0x80011198u, 0x1440fff8u}, {0x80060f60u, 0x1440ffe9u},
        {0x80011ab0u, 0x1600fff4u}, {0x800639f0u, 0x1440fff5u},
        {0x80063a10u, 0x1040ffedu}
    };
    for (size_t i = 0; i < sizeof edges / sizeof edges[0]; ++i)
        if (!psx_mod_register_instruction_plugin("phantom.idle", edges[i][0],
                                                  edges[i][1], idle_edge))
            abort();
}
