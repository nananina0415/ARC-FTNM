#include "proc.h"
#include "device/types.h"

_Noreturn void proc_enter_bios(uint64_t executable, uint64_t location, long crash_count,
                              long crash_cause, uintptr_t bios);

static uintptr_t bios_address(void) {
    const mmio_entry_t* e = mmio_find(DEV_BIOS_ROM);
    return e ? mmio_base(e->block) : 0;
}

static int bios_supports_folders(uintptr_t bios) {
    // rom/main.s는 진입 명령 3개 다음의 정렬된 octa에 "NNIXDIR1"을 둔다.
    return *(const volatile uint64_t*)(bios + 16) == UINT64_C(0x4E4E495844495231);
}

int proc_folder_apps_supported(void) {
    uintptr_t bios = bios_address();
    return bios && bios_supports_folders(bios);
}

long proc_execve(uint32_t exe_cluster, uint32_t exe_size, uint32_t link_cluster, uint32_t directory_cluster,
                 long crash_count, long crash_cause) {
    uintptr_t bios = bios_address();
    if (!bios || exe_cluster < 2 || ((exe_size || directory_cluster) && !bios_supports_folders(bios)))
        return -1;
    uint64_t executable = ((uint64_t)exe_size << 32) | exe_cluster;
    uint64_t location = ((uint64_t)directory_cluster << 32) | link_cluster;
    proc_enter_bios(executable, location, crash_count, crash_cause, bios);
}
