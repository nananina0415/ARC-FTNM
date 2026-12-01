#include "proc.h"
#include "device/types.h"

_Noreturn void proc_enter_bios(long exe_cluster, long link_cluster, long crash_count,
                              long crash_cause, long bios);

long proc_execve(long exe_cluster, long link_cluster, long crash_count, long crash_cause) {
    const mmio_entry_t* e = mmio_find(DEV_BIOS_ROM);
    if (!e) return -1;
    long bios = (long)mmio_base(e->block);
    proc_enter_bios(exe_cluster, link_cluster, crash_count, crash_cause, bios);
}
