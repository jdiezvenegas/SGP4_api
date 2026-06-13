CC = gcc
CFLAGS = -Wall -Wextra -O2
LDFLAGS = -lm

TARGET = test_sgp4
SRCS = main.c SGP4.c SGP4_interface.c

all: compile bin

clean:
	rm -f $(TARGET) main *.tle

compile:
	$(CC) $(CFLAGS) $(SRCS) -o $(TARGET) $(LDFLAGS)

bin:
	@if [ -f iss.tle ]; then \
		./$(TARGET) iss.tle; \
	else \
		echo "No TLE file found. Run ./download_sats.sh first."; \
	fi
