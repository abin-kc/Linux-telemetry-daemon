CC = gcc
CFLAGS = -Wall -Wextra -g

all: sensor_app dashboard_app

sensor_app: src/main.c
	$(CC) $(CFLAGS) -pthread src/main.c -o sensor_app

dashboard_app: src/client.c
	$(CC) $(CFLAGS) src/client.c -o dashboard_app

clean:
	rm -f sensor_app dashboard_app
