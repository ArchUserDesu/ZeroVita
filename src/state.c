#include "state.h"

#include <psp2/io/fcntl.h>
#include <psp2/io/stat.h>
#include <psp2/kernel/threadmgr.h>

int path_exists(const char *path) {
    SceIoStat info;
    return sceIoGetstat(path, &info) >= 0;
}

int write_file(const char *path, const void *data, unsigned length) {
    SceUID fd = sceIoOpen(path, SCE_O_WRONLY | SCE_O_CREAT, 0666);
    if (fd < 0) return fd;
    int written = length ? sceIoWrite(fd, data, length) : 0;
    int closed = sceIoClose(fd);
    if (written < 0) return written;
    if (written != (int)length) return -1;
    return closed;
}

uint64_t read_network(void) {
    SceUID fd = sceIoOpen(NETWORK_PATH, SCE_O_RDONLY, 0);
    if (fd < 0) return 0;
    char value[18];
    int count = sceIoRead(fd, value, sizeof value);
    sceIoClose(fd);
    if (count != 16 && (count != 17 || value[16] != '\n')) return 0;
    uint64_t network = 0;
    for (unsigned i = 0; i < 16; ++i) {
        unsigned c = value[i];
        if (c >= '0' && c <= '9') c -= '0';
        else if (c >= 'a' && c <= 'f') c -= 'a' - 10;
        else if (c >= 'A' && c <= 'F') c -= 'A' - 10;
        else return 0;
        network = (network << 4) | c;
    }
    return network;
}

int read_status(Status *status) {
    SceUID fd = sceIoOpen(STATUS_PATH, SCE_O_RDONLY, 0);
    if (fd < 0) return 0;
    int size = sceIoRead(fd, status, sizeof *status);
    sceIoClose(fd);
    uint64_t now = sceKernelGetSystemTimeWide();
    return size == sizeof *status && status->phase >= STARTING && status->phase <= STOPPED
        && status->ip[sizeof status->ip - 1] == '\0'
        && status->updated <= now && now - status->updated < 7000000;
}
