#include <stdio.h>
#include <unistd.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <string.h>

#define SOCKET_PATH "/tmp/telemetry.sock"

typedef struct {
    int id;
    float temperature;
} SensorReading;

int main(void) {
    int sock_fd = socket(AF_UNIX, SOCK_STREAM, 0);

    struct sockaddr_un addr;
    memset(&addr, 0, sizeof(addr));
    addr.sun_family = AF_UNIX;
    strcpy(addr.sun_path, SOCKET_PATH);

    printf("[Dashboard] Waiting for sensor_app...\n");
    while (connect(sock_fd, (struct sockaddr *)&addr, sizeof(addr)) == -1) {
        usleep(500000); // Retry every 500ms
    }

    printf("[Dashboard] Connected! Listening for readings...\n");

    SensorReading incoming;
    while (read(sock_fd, &incoming, sizeof(incoming)) > 0) {
        printf("[Dashboard] Sensor #%d -> %.1f C\n",
               incoming.id, incoming.temperature);
    }

    printf("[Dashboard] sensor_app shut down.\n");
    close(sock_fd);
    return 0;
}
