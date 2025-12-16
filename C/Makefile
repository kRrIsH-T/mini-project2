# Makefile for Office Bakery Simulation

CC = gcc
CFLAGS = -Wall -Wextra -g -pthread
TARGET = bakery

.PHONY: all clean run test

all: $(TARGET)

$(TARGET): bakery_complete.c
	$(CC) $(CFLAGS) -o $(TARGET) bakery_complete.c
	@echo ""
	@echo "════════════════════════════════════════════"
	@echo "  Office Bakery Simulation compiled!"
	@echo "  Run with: ./$(TARGET) < input.txt"
	@echo "════════════════════════════════════════════"

clean:
	rm -f $(OBJS) $(TARGET)
	@echo "Cleaned build artifacts."

test: $(TARGET)
	@echo "Running Example 1..."
	@echo "10 Customer 1" > test1.txt
	@echo "11 Customer 2" >> test1.txt
	@echo "12 Customer 3" >> test1.txt
	@echo "<EOF>" >> test1.txt
	./$(TARGET) < test1.txt
	@rm test1.txt

test2: $(TARGET)
	@echo "Running Example 2..."
	@echo "21 Customer 1245" > test2.txt
	@echo "22 Customer 2356" >> test2.txt
	@echo "23 Customer 3157" >> test2.txt
	@echo "24 Customer 4890" >> test2.txt
	@echo "25 Customer 5123" >> test2.txt
	@echo "26 Customer 6382" >> test2.txt
	@echo "<EOF>" >> test2.txt
	./$(TARGET) < test2.txt
	@rm test2.txt

help:
	@echo "Office Bakery Makefile"
	@echo "======================"
	@echo "  make          - Build the project"
	@echo "  make clean    - Remove build artifacts"
	@echo "  make test     - Run example 1"
	@echo "  make test2    - Run example 2"
	@echo "  make help     - Show this help message"
