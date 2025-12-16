# Makefile for C-Shark Packet Sniffer

CC = gcc
CFLAGS = -Wall -Wextra -g -O2
LDFLAGS = -lpcap

TARGET = cshark
SRCS = main.c interface.c ui.c capture.c session.c analyzer.c inspect.c utils.c
OBJS = $(SRCS:.c=.o)
HEADER = cshark.h

.PHONY: all clean run

all: $(TARGET)

$(TARGET): $(OBJS)
	$(CC) $(CFLAGS) -o $(TARGET) $(OBJS) $(LDFLAGS)
	@echo ""
	@echo "═══════════════════════════════════════════════════════════"
	@echo "  C-Shark compiled successfully!"
	@echo "  Run with: sudo ./$(TARGET)"
	@echo "═══════════════════════════════════════════════════════════"

%.o: %.c $(HEADER)
	$(CC) $(CFLAGS) -c $< -o $@

clean:
	rm -f $(OBJS) $(TARGET)
	@echo "Cleaned build artifacts."

run: $(TARGET)
	@echo "Note: C-Shark requires root privileges to capture packets."
	@echo "Running with sudo..."
	sudo ./$(TARGET)

help:
	@echo "C-Shark Makefile"
	@echo "================"
	@echo "  make          - Build the project"
	@echo "  make clean    - Remove build artifacts"
	@echo "  make run      - Build and run with sudo"
	@echo "  make help     - Show this help message"
