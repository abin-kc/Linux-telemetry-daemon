#include <stdio.h>
#include <stdbool.h>
#include <pthread.h>
#include <unistd.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <string.h>
#include <signal.h>

#define BUFFER_SIZE 5
#define SOCKET_PATH "/tmp/telemetry.sock"

typedef struct {
    int id;
    float temperature;
} SensorReading;

// Shared Ring Buffer
SensorReading buffer[BUFFER_SIZE];
int head = 0;
int tail = 0;
int count = 0;

// Daemon running flag (modified by Ctrl+C signal handler)
volatile sig_atomic_t keep_running = 1; //volatile means keep a close eye on it.. idk sig_atomic_t some stupid reason

pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
pthread_cond_t data_ready = PTHREAD_COND_INITIALIZER;

int client_fd = -1; // just to initialise

// Runs automatically when user presses Ctrl+C (SIGINT)
void handle_sigint(int sig) {
    (void)sig;
    keep_running = 0;
}

bool push_reading(SensorReading data) {
    pthread_mutex_lock(&lock);

    if (count == BUFFER_SIZE) {
        printf("[Producer] Buffer full! Dropping #%d\n", data.id);
        pthread_mutex_unlock(&lock);
        return false;
    }

    buffer[head] = data;
    head = (head + 1) % BUFFER_SIZE;
    count++;

    pthread_cond_signal(&data_ready);
    pthread_mutex_unlock(&lock);
    return true;
}

bool pop_reading(SensorReading *out) {
    pthread_mutex_lock(&lock);

    while (count == 0 && keep_running) {
        pthread_cond_wait(&data_ready, &lock);
    }

    // Exit cleanly if buffer is empty and Ctrl+C was pressed
    if (count == 0 && !keep_running) {
        pthread_mutex_unlock(&lock);
        return false;
    }

    *out = buffer[tail];
    tail = (tail + 1) % BUFFER_SIZE;
    count--;

    pthread_mutex_unlock(&lock);
    return true;
}

void *producer_thread(void *arg) {
    (void)arg;
    int id = 1;

    while (keep_running) {
        float temp = 36.0f + ((id % 10) * 0.5f);
        SensorReading r = {id, temp};

        printf("[Producer] Pushing Sensor #%d (%.1f C)\n", r.id, r.temperature);
        push_reading(r);
        id++;
        usleep(300000);
    }

    // Wake up consumer_thread in case it is sleeping on pthread_cond_wait
    pthread_mutex_lock(&lock);
    pthread_cond_broadcast(&data_ready);
    pthread_mutex_unlock(&lock);
    return NULL;
}

void *consumer_thread(void *arg) {
    (void)arg;
    SensorReading current;

    while (pop_reading(&current)) {
        printf("  --> [Consumer] Sending Sensor #%d over socket\n", current.id);
        if (write(client_fd, &current, sizeof(current)) <= 0) {                      ///IMP
            printf("  --> [Consumer] Dashboard disconnected.\n");
            break;
        }
    }

    printf("  --> [Consumer] Shutting down cleanly.\n");
    return NULL;
}

int main(void) {
    // Ignore SIGPIPE if dashboard_app closes early.. usually if ctrl+c in dashboard the sensor.c also stops abruptly mid writing(sigpipe). sig_ign ignores it write returns = -1 and program ends normally
    signal(SIGPIPE, SIG_IGN);

    // Register Ctrl+C (SIGINT) handler
    struct sigaction sa;
    memset(&sa, 0, sizeof(sa));
    sa.sa_handler = handle_sigint;
    sigaction(SIGINT, &sa, NULL);

    // 1. Setup UNIX Domain Socket server
    int server_fd = socket(AF_UNIX, SOCK_STREAM, 0);

    struct sockaddr_un addr;
    memset(&addr, 0, sizeof(addr));
    addr.sun_family = AF_UNIX;
    strcpy(addr.sun_path, SOCKET_PATH);

    unlink(SOCKET_PATH);
    bind(server_fd, (struct sockaddr *)&addr, sizeof(addr));
    listen(server_fd, 1);

    printf("[Server] Waiting for dashboard_app to connect (Press Ctrl+C to stop)...\n");
    client_fd = accept(server_fd, NULL, NULL);
    if (client_fd == -1) {
        close(server_fd);
        unlink(SOCKET_PATH);
        printf("\n[Server] Exited cleanly before client connected.\n");
        return 0;
    }

    printf("[Server] Dashboard connected! Streaming live telemetry...\n");

    // 2. Start Producer & Consumer threads
    pthread_t prod_tid, cons_tid;
    pthread_create(&prod_tid, NULL, producer_thread, NULL);
    pthread_create(&cons_tid, NULL, consumer_thread, NULL);

    pthread_join(prod_tid, NULL);
    pthread_join(cons_tid, NULL);

    // 3. Clean up sockets
    close(client_fd);
    close(server_fd);
    unlink(SOCKET_PATH);
    printf("\n[Server] All resources freed. Goodbye!\n");
    return 0;
}
