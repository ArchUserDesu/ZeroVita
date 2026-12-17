#include "state.h"

#include <psp2/bgapputil.h>
#include <psp2/io/fcntl.h>
#include <psp2/kernel/processmgr.h>
#include <psp2/kernel/threadmgr.h>
#include <psp2/sysmodule.h>

int start_background(uint64_t network) {
    Status status = {0};

    // Keep app0 mounted until AppMgr hands it to the background process.
    const SceUID mount = sceIoOpen("app0:eboot.bin", SCE_O_RDONLY, 0);
    int rc = mount < 0 ? mount : sceSysmoduleLoadModule(SCE_SYSMODULE_BG_APP_UTIL);
    if (rc >= 0 && path_exists(STOP_PATH)) rc = sceIoRemove(STOP_PATH);
    if (rc >= 0) {
        sceIoRemove(STATUS_PATH);
        rc = sceBgAppUtilStartBgApp(0);
    }
    if (rc < 0) {
        status = (Status){
            .network = network, .updated = sceKernelGetSystemTimeWide(),
            .phase = FAILED, .error = rc,
        };
        write_file(STATUS_PATH, &status, sizeof status);
    }
    sceKernelExitProcess(rc < 0);
    return rc;
}
