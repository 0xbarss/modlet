CC = gcc
CFLAGS = -Wall -Wextra -Wpedantic -g -Iinclude

BUILD_DIR = build
TARGET = build/modlet

MAIN_SRC = src/main.c

$(BUILD_DIR):
	mkdir -p $(BUILD_DIR)

$(TARGET): $(MAIN_SRC) | $(BUILD_DIR)
	$(CC) $(CFLAGS) $(MAIN_SRC) -o $(TARGET)

run: $(TARGET)
	./$(TARGET)

clear:
	rm -rf $(BUILD_DIR)
