#include "ZeroTierSockets.h"

#include <psp2/kernel/threadmgr.h>
#include <psp2/net/net.h>

struct PendingBytes {
    unsigned char data[8192];
    int offset = 0;
    int length = 0;
    bool eof = false;

    bool pending() const { return offset < length; }
    void reset(int count) { offset = 0; length = count; }
};

int forward_bridge(int overlay, bool (*active)()) {
    int bridge = sceNetSocket("zt-bridge-forward", SCE_NET_AF_INET, SCE_NET_SOCK_STREAM, 0);
    if (bridge < 0) return bridge;
    SceNetSockaddrIn addr = {};
    addr.sin_len = sizeof(addr);
    addr.sin_family = SCE_NET_AF_INET;
    addr.sin_port = sceNetHtons(1348);
    addr.sin_addr.s_addr = sceNetHtonl(SCE_NET_INADDR_LOOPBACK);
    int rc = sceNetConnect(bridge, (SceNetSockaddr *)&addr, sizeof(addr));
    if (rc < 0) {
        sceNetSocketClose(bridge);
        return rc;
    }

    // Keep the buffers off the Vita main thread’s small stack.
    static PendingBytes upload, download;
    upload.reset(0);
    download.reset(0);
    upload.eof = download.eof = false;
    bool bridge_write_closed = false;
    uint64_t last_activity = sceKernelGetSystemTimeWide();
    while (active() && sceKernelGetSystemTimeWide() - last_activity < UINT64_C(30000000)) {
        bool progress = false;
        if (!upload.pending() && !upload.eof) {
            int count = zts_bsd_recv(overlay, upload.data, sizeof(upload.data), ZTS_MSG_DONTWAIT);
            if (count > 0) upload.reset(count);
            else if (count == 0) upload.eof = true;
            else if (zts_errno != ZTS_EWOULDBLOCK) break;
        }
        if (upload.pending()) {
            int count = sceNetSend(bridge, upload.data + upload.offset,
                                   upload.length - upload.offset, SCE_NET_MSG_DONTWAIT);
            if (count > 0) { upload.offset += count; progress = true; }
            else if (count != (int)SCE_NET_ERROR_EWOULDBLOCK) break;
        } else if (upload.eof && !bridge_write_closed) {
            sceNetShutdown(bridge, SCE_NET_SHUT_WR);
            bridge_write_closed = true;
        }

        if (!download.pending() && !download.eof) {
            int count = sceNetRecv(bridge, download.data, sizeof(download.data), SCE_NET_MSG_DONTWAIT);
            if (count > 0) download.reset(count);
            else if (count == 0) download.eof = true;
            else if (count != (int)SCE_NET_ERROR_EWOULDBLOCK) break;
        }
        if (download.pending()) {
            int count = zts_bsd_send(overlay, download.data + download.offset,
                                     download.length - download.offset, ZTS_MSG_DONTWAIT);
            if (count > 0) { download.offset += count; progress = true; }
            else if (zts_errno != ZTS_EWOULDBLOCK) break;
        } else if (download.eof) {
            break;
        }
        if (progress) last_activity = sceKernelGetSystemTimeWide();
        else sceKernelDelayThread(2000);
    }
    zts_shutdown_wr(overlay);
    sceNetSocketClose(bridge);
    return 0;
}
