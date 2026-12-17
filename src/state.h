#ifndef ZEROVITA_STATE_H
#define ZEROVITA_STATE_H

#include <stdint.h>

#define DATA_DIR "ux0:data/zerovita"
#define NETWORK_PATH DATA_DIR "/network.txt"
#define STATUS_PATH DATA_DIR "/status.bin"
#define STOP_PATH DATA_DIR "/stop"
#define CONNECT_PATH DATA_DIR "/connect"

enum Phase {
    STARTING, CONNECTING, AUTHORIZE, CONNECTED, NETWORK_NOT_FOUND,
    UPDATE_REQUIRED, LOGIN_REQUIRED, NO_IPV4, RELAY_ERROR, FAILED, STOPPED
};

typedef struct Status {
    uint64_t network, node, updated;
    int phase, error;
    char ip[16];
} Status;

#ifdef __cplusplus
extern "C" {
#endif
int path_exists(const char *path);
int write_file(const char *path, const void *data, unsigned length);
uint64_t read_network(void);
int read_status(Status *status);
#ifdef __cplusplus
}
#endif
#endif
