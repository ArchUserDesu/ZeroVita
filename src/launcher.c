#include "font8x8.h"
#include "state.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <psp2/ctrl.h>
#include <psp2/display.h>
#include <psp2/kernel/clib.h>
#include <psp2/kernel/sysmem.h>
#include <psp2/gxm.h>
#include <psp2/io/fcntl.h>
#include <psp2/io/stat.h>
#include <psp2/kernel/processmgr.h>
#include <psp2/kernel/threadmgr.h>
#include <psp2/sharedfb.h>

unsigned int _newlib_heap_size_user = 512 * 1024;

enum { WIDTH = 960, HEIGHT = 544 };
#define INK 0xff22140dU
#define PANEL 0xff34291cU
#define LIGHT 0xfff5f3e6U
#define MUTED 0xffbfae8dU
#define MINT 0xffacff1fU
#define AMBER 0xff69cbffU

typedef struct Page {
    uint64_t network, stopping;
    int editing, selected, length;
    char entry[17], feedback[64];
} Page;

static uint32_t (*frame)[WIDTH];

int start_background(uint64_t network);

static void fill(int x, int y, int w, int h, uint32_t color) {
    for (int dy = 0; dy < h; ++dy) {
        uint32_t *row = frame[y + dy] + x;
        for (int dx = 0; dx < w; ++dx) row[dx] = color;
    }
}

static void label(int x, int y, const char *value, int scale, uint32_t color) {
    for (; *value && x + 8 * scale <= WIDTH; ++value, x += 8 * scale) {
        unsigned c = (unsigned char)*value;
        if (c >= 128) continue;
        for (int row = 0; row < 8; ++row) {
            unsigned bits = font8x8_basic[c][row];
            for (int column = 0; column < 8; ++column)
                if (bits & (1U << column))
                    fill(x + column * scale, y + row * scale, scale, scale, color);
        }
    }
}

static void heading(void) {
    fill(0, 0, WIDTH, HEIGHT, INK);
    fill(0, 0, WIDTH, 6, MINT);
    label(42, 30, "ZeroVita", 5, LIGHT);
    label(44, 83, "ZEROTIER  /  PS VITA", 2, MUTED);
}

static void dashboard(const Page *page, const Status *status, int active) {
    const char *title = "Disconnected";
    const char *message = "Set a network ID to get started.";
    uint32_t accent = MUTED;
    if (active) {
        title = "Connecting";
        message = "Waiting for ZeroTier and an internet connection.";
        switch (status->phase) {
            case AUTHORIZE:
                title = "Authorization needed";
                message = "Authorize the node below at my.zerotier.com.";
                accent = AMBER;
                break;
            case CONNECTED:
                title = "Connected";
                message = "Press the PS button to return to LiveArea.";
                accent = MINT;
                break;
            case NETWORK_NOT_FOUND:
                title = "Network not found";
                message = "Disconnect, then double-check the network ID.";
                accent = AMBER;
                break;
            case UPDATE_REQUIRED:
                title = "Client update required";
                message = "This network requires a newer ZeroTier client.";
                accent = AMBER;
                break;
            case LOGIN_REQUIRED:
                title = "Network login required";
                message = "This network requires a separate member login.";
                accent = AMBER;
                break;
            case NO_IPV4:
                title = "Waiting for IPv4";
                message = "Assign an IPv4 address to this member in Central.";
                accent = AMBER;
                break;
            case RELAY_ERROR:
                title = "Connected / relay unavailable";
                message = "The background service is retrying its relay.";
                accent = AMBER;
                break;
            default: break;
        }
    } else if (page->network) {
        message = "Choose Connect, then open ZeroVita again.";
    }
    if (page->stopping) {
        title = "Disconnecting";
        message = "Waiting for the background service to exit.";
    }

    fill(40, 119, 880, 282, PANEL);
    fill(40, 119, 5, 282, accent);
    label(66, 143, title, 3, accent);
    label(66, 187, message, 2, LIGHT);

    char value[40];
    label(66, 251, "NETWORK ID", 2, MUTED);
    label(390, 251, "NODE ID", 2, MUTED);
    label(664, 251, "OVERLAY IPV4", 2, MUTED);
    snprintf(value, sizeof value, "%016llx", (unsigned long long)(active ? status->network : page->network));
    label(66, 284, active || page->network ? value : "-", 2, LIGHT);
    snprintf(value, sizeof value, "%010llx", (unsigned long long)status->node);
    label(390, 284, active && status->node < (UINT64_C(1) << 40) && status->node ? value : "-", 2, LIGHT);
    label(664, 284, active && status->ip[0] ? status->ip : "-", 2, LIGHT);
    label(66, 352, active && (status->phase == CONNECTED || status->phase == AUTHORIZE)
        ? "TCP 1348 forwards to VitaAgentBridge when installed." : page->feedback, 2, MUTED);

    if (active) label(43, 446, "CIRCLE  Disconnect", 2, LIGHT);
    else if (!page->stopping) {
        label(43, 446, "CROSS  Connect", 2, MINT);
        label(347, 446, "SQUARE  Edit network", 2, LIGHT);
    }
    label(43, 494, "START  Return to LiveArea", 2, MUTED);
}

static const char hex[] = "0123456789abcdef";

static void keyboard(const Page *page) {
    label(43, 124, "Enter your 16-character network ID", 3, LIGHT);
    fill(40, 172, 880, 70, PANEL);
    for (int i = 0; i < 16; ++i) {
        char character[] = {i < page->length ? page->entry[i] : '_', 0};
        label(63 + i * 47, 196, character, 3, i == page->length ? MINT : LIGHT);
    }
    for (int i = 0; i < 16; ++i) {
        int x = 42 + (i % 8) * 111;
        int y = 273 + (i / 8) * 62;
        char character[] = {hex[i], 0};
        fill(x, y, 98, 50, i == page->selected ? MINT : PANEL);
        label(x + 38, y + 14, character, 3, i == page->selected ? INK : LIGHT);
    }
    label(43, 414, page->feedback, 2, AMBER);
    label(43, 450, "D-PAD Select   CROSS Type   SQUARE Erase", 2, LIGHT);
    label(43, 492, "START Save     CIRCLE Cancel", 2, MUTED);
}

static void edit_network(Page *page, unsigned pressed) {
    int selected = page->selected;
    if (pressed & SCE_CTRL_LEFT) selected = (selected & 8) | ((selected + 7) & 7);
    if (pressed & SCE_CTRL_RIGHT) selected = (selected & 8) | ((selected + 1) & 7);
    if (pressed & (SCE_CTRL_UP | SCE_CTRL_DOWN)) selected ^= 8;
    page->selected = selected;
    if ((pressed & SCE_CTRL_CROSS) && page->length < 16) {
        page->entry[page->length++] = hex[selected];
        page->entry[page->length] = '\0';
    }
    if ((pressed & SCE_CTRL_SQUARE) && page->length > 0) page->entry[--page->length] = '\0';
    if (pressed & SCE_CTRL_CIRCLE) {
        page->editing = 0;
        page->feedback[0] = '\0';
    }
    if (pressed & SCE_CTRL_START) {
        uint64_t id = strtoull(page->entry, NULL, 16);
        if (page->length != 16 || !id) strcpy(page->feedback, "Enter a valid 16-character ID.");
        else {
            int rc = write_file(NETWORK_PATH, page->entry, 16);
            if (rc < 0) {
                snprintf(page->feedback, sizeof page->feedback, "Could not save network ID (%08x).", (unsigned)rc);
                return;
            }
            page->network = id;
            page->editing = 0;
            page->feedback[0] = '\0';
        }
    }
}

static int valid_frame(const SceSharedFbInfo *info) {
    uintptr_t first = (uintptr_t)info->fb_base, second = (uintptr_t)info->fb_base2;
    const unsigned pitch = info->stride >= WIDTH * 4 ? info->stride / 4 : info->stride;
    if (pitch != WIDTH && pitch != 1024) return 0;
    const unsigned bytes = pitch * HEIGHT * sizeof(uint32_t);
    return first && second >= first
        && info->fb_size > 0 && (unsigned)info->fb_size >= bytes
        && second - first <= (unsigned)info->fb_size - bytes
        && info->index >= 1 && info->index <= 2
        && info->width == WIDTH && info->height == HEIGHT;
}

static SceUID open_framebuffer(void) {
    const SceGxmInitializeParams options = {
        .flags = 0x0a, .displayQueueMaxPendingCount = 1,
        .parameterBufferSize = 0x40000
    };
    sceGxmVshInitialize(&options);
    for (int attempt = 0; attempt < 30; ++attempt) {
        SceUID fb = _sceSharedFbOpen(1, 0x03600000);
        if (fb >= 0) {
            SceSharedFbInfo info = {0};
            if (sceSharedFbGetInfo(fb, &info) >= 0 && valid_frame(&info) && info.index != 1)
                return fb;
            sceSharedFbClose(fb);
        }
        sceKernelDelayThread(50000);
    }
    return -1;
}

int main(void) {
    sceIoMkdir(DATA_DIR, 0700);
    Page page = {.network = read_network()};
    Status previous = {0};
    int fresh = read_status(&previous);
    int pending = path_exists(CONNECT_PATH);
    // Start from a new LiveArea launch before mapping the shared framebuffer.
    if (page.network && (pending || (!fresh && !path_exists(STOP_PATH)))) {
        if (pending) sceIoRemove(CONNECT_PATH);
        return start_background(page.network);
    }

    const unsigned frame_bytes = WIDTH * HEIGHT * sizeof(uint32_t);
    const unsigned allocation = (frame_bytes + 4095) & ~4095U;
    SceUID block = sceKernelAllocMemBlock("ZeroVita frame", SCE_KERNEL_MEMBLOCK_TYPE_USER_RW,
                                         allocation, NULL);
    if (block < 0) return 1;
    void *address = NULL;
    if (sceKernelGetMemBlockBase(block, &address) < 0 || !address) {
        sceKernelFreeMemBlock(block);
        return 1;
    }
    frame = address;
    const SceUID fb = open_framebuffer();
    unsigned old_buttons = 0;
    int unseen_frames = 0;
    if (fb >= 0) for (;;) {
        uint64_t now = sceKernelGetSystemTimeWide();
        Status status = {0};
        int fresh = read_status(&status);
        int active = fresh && status.phase != FAILED && status.phase != STOPPED;
        if (page.stopping && (!active || now - page.stopping > 15000000)) page.stopping = 0;
        if (fresh && status.phase == FAILED)
            snprintf(page.feedback, sizeof page.feedback, "Service error %08x. Try Connect again.", (unsigned)status.error);

        SceCtrlData input = {0};
        sceCtrlPeekBufferPositive(0, &input, 1);
        unsigned pressed = input.buttons & ~old_buttons;
        old_buttons = input.buttons;
        if (page.editing) edit_network(&page, pressed);
        else if (pressed & SCE_CTRL_START) break;
        else if ((pressed & SCE_CTRL_CIRCLE) && active && !page.stopping) {
            if (write_file(STOP_PATH, "", 0) >= 0) page.stopping = now;
            else strcpy(page.feedback, "Could not stop the service.");
        } else if (!active && !page.stopping) {
            if (pressed & SCE_CTRL_SQUARE) {
                page.editing = 1;
                page.entry[0] = '\0';
                page.length = 0;
                page.feedback[0] = '\0';
            } else if (pressed & SCE_CTRL_CROSS) {
                if (!page.network) {
                    page.editing = 1;
                    page.feedback[0] = '\0';
                } else {
                    int rc = write_file(CONNECT_PATH, "", 0);
                    if (rc >= 0) break;
                    snprintf(page.feedback, sizeof page.feedback,
                        "Could not queue connection (%08x).", (unsigned)rc);
                }
            }
        }

        heading();
        if (page.editing) keyboard(&page);
        else dashboard(&page, &status, active);

        SceSharedFbInfo info = {0};
        info.vsync = 1;
        if (sceSharedFbBegin(fb, &info) >= 0) {
            if (valid_frame(&info)) {
                sceDisplayWaitVblankStart();
                unsigned stride = info.stride >= WIDTH * 4 ? info.stride / 4 : info.stride;
                uint32_t *back = info.fb_base2;
                if (stride == WIDTH) sceClibMemcpy(back, frame, frame_bytes);
                else for (unsigned y = 0; y < HEIGHT; ++y)
                    sceClibMemcpy(back + y * stride, frame[y], sizeof frame[y]);
                unseen_frames = 0;
            } else ++unseen_frames;
            sceSharedFbEnd(fb);
        } else ++unseen_frames;
        if (unseen_frames >= 40) break;
        sceKernelDelayThread(1000);
    }

    if (fb >= 0) sceSharedFbClose(fb);
    sceKernelFreeMemBlock(block);
    sceKernelExitProcess(0);
    return 0;
}
