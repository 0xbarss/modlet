BUILD_DIR ?= build
CMAKE ?= cmake
CTEST ?= ctest
CMAKE_ARGS ?=

.PHONY: all configure build test run clean

all: build

configure:
	$(CMAKE) -S . -B $(BUILD_DIR) -DCMAKE_BUILD_TYPE=Debug $(CMAKE_ARGS)

build: configure
	$(CMAKE) --build $(BUILD_DIR)

test: build
	$(CTEST) --test-dir $(BUILD_DIR) --output-on-failure

run: build
	./$(BUILD_DIR)/modlet_hello

clean:
	$(CMAKE) -E rm -rf $(BUILD_DIR)
