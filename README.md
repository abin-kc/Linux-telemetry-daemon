# Embedded Linux Telemetry Daemon (Pure C)

A multi-threaded, multi-process telemetry system written in pure C on Linux, simulating an ECU sensor daemon (`sensor_app`) streaming live readings to a separate display process (`dashboard_app`) over a UNIX Domain Socket.

## Architecture
- **Thread-Safe Ring Buffer:** Fixed-size circular buffer (`BUFFER_SIZE = 5`) with modulo index wrapping and zero dynamic memory allocation (`malloc`-free).
- **POSIX Concurrency (`pthread`):** Producer and consumer threads synchronized with `pthread_mutex_t` and `pthread_cond_wait` (zero busy-waiting).
- **Inter-Process Communication (`AF_UNIX`):** Stream socket (`/tmp/telemetry.sock`) transferring raw `SensorReading` structs between processes, with a client retry loop (`connect` + `usleep`) to handle startup race conditions.
- **Graceful Daemon Shutdown (`SIGINT`):** Uses `sigaction` and `volatile sig_atomic_t` to catch `Ctrl+C`, wake sleeping threads, close file descriptors, and unlink the socket file cleanly.

## Build & Run
```bash
make
./dashboard_app   # Terminal 2
./sensor_app      # Terminal 1
