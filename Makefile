# ╔══════════════════════════════════════════════════════════════════════════╗
# ║  ASH Shell - Makefile                                                   ║
# ║  Developed by Ahsan, NIT Srinagar.                                     ║
# ║                                                                         ║
# ║  A systems-level project focusing on Linux Process Management           ║
# ║  and Kernel Interfacing.                                                ║
# ╚══════════════════════════════════════════════════════════════════════════╝
#
# Usage:
#   make          - Build the ASH shell binary
#   make debug    - Build with debug symbols and sanitizers
#   make clean    - Remove all build artifacts
#   make install  - Install to /usr/local/bin (requires sudo)
#   make uninstall - Remove from /usr/local/bin

# ─── Compiler Configuration ──────────────────────────────────────────────────
CC       = gcc
CFLAGS   = -Wall -Wextra -Werror -pedantic -std=c11
# -Wall:     Enable all common warnings
# -Wextra:   Enable additional warnings
# -Werror:   Treat warnings as errors (enforce clean code)
# -pedantic: Strict ISO C compliance
# -std=c11:  Use C11 standard (compatible with POSIX extensions)

# POSIX feature test macros (also defined in ash.h, but repeated here
# for any translation units that might not include it first)
CFLAGS  += -D_POSIX_C_SOURCE=200809L -D_GNU_SOURCE

# Include directory
CFLAGS  += -I./include

# Linker flags (no external libraries needed — pure POSIX)
LDFLAGS  =

# ─── Debug Build Configuration ───────────────────────────────────────────────
# -g:                Generate debug symbols for gdb
# -O0:               Disable optimization for accurate debugging
# -fsanitize=address: Enable AddressSanitizer (detects buffer overflows,
#                     use-after-free, memory leaks at runtime)
# -fsanitize=undefined: Detect undefined behavior at runtime
DEBUG_CFLAGS  = -g -O0 -fsanitize=address,undefined -DASH_DEBUG
DEBUG_LDFLAGS = -fsanitize=address,undefined

# ─── Release Build Optimization ──────────────────────────────────────────────
RELEASE_CFLAGS = -O2
# -O2: Enable level 2 optimization (good performance without excessive
#      compilation time or code size increase)

# ─── File Structure ──────────────────────────────────────────────────────────
SRC_DIR  = src
INC_DIR  = include
BUILD_DIR = build
BIN_DIR  = bin

# Source files (wildcard finds all .c files in src/)
SOURCES  = $(wildcard $(SRC_DIR)/*.c)

# Object files (replace src/ with build/ and .c with .o)
OBJECTS  = $(patsubst $(SRC_DIR)/%.c, $(BUILD_DIR)/%.o, $(SOURCES))

# Binary name and path
TARGET   = ash
BIN      = $(BIN_DIR)/$(TARGET)

# Installation directory
PREFIX   = /usr/local

# ─── Default Target ──────────────────────────────────────────────────────────
.PHONY: all
all: CFLAGS += $(RELEASE_CFLAGS)
all: $(BIN)
	@echo ""
	@echo "  \033[1;32m✓ ASH Shell built successfully!\033[0m"
	@echo "  \033[0;36m  Binary: $(BIN)\033[0m"
	@echo "  \033[0;36m  Run:    ./$(BIN)\033[0m"
	@echo ""

# ─── Link object files into the final binary ─────────────────────────────────
# $@ = target name (bin/ash)
# $^ = all prerequisites (all .o files)
$(BIN): $(OBJECTS) | $(BIN_DIR)
	$(CC) $(CFLAGS) $(LDFLAGS) -o $@ $^

# ─── Compile each .c file into a .o object file ──────────────────────────────
# $< = first prerequisite (the .c file)
# $@ = target name (the .o file)
# The pipe '|' makes build/ an order-only prerequisite (create dir if needed
# but don't rebuild .o if dir timestamp changes)
$(BUILD_DIR)/%.o: $(SRC_DIR)/%.c | $(BUILD_DIR)
	$(CC) $(CFLAGS) -c $< -o $@

# ─── Create build directories ────────────────────────────────────────────────
$(BUILD_DIR):
	mkdir -p $(BUILD_DIR)

$(BIN_DIR):
	mkdir -p $(BIN_DIR)

# ─── Debug Build ──────────────────────────────────────────────────────────────
.PHONY: debug
debug: CFLAGS  += $(DEBUG_CFLAGS)
debug: LDFLAGS += $(DEBUG_LDFLAGS)
debug: $(BIN)
	@echo ""
	@echo "  \033[1;33m⚠ ASH Shell built in DEBUG mode\033[0m"
	@echo "  \033[0;36m  AddressSanitizer and UBSan enabled\033[0m"
	@echo "  \033[0;36m  Binary: $(BIN)\033[0m"
	@echo ""

# ─── Clean Build Artifacts ───────────────────────────────────────────────────
.PHONY: clean
clean:
	rm -rf $(BUILD_DIR) $(BIN_DIR)
	@echo "  \033[1;32m✓ Clean complete\033[0m"

# ─── Install to System ───────────────────────────────────────────────────────
.PHONY: install
install: all
	install -m 755 $(BIN) $(PREFIX)/bin/$(TARGET)
	@echo "  \033[1;32m✓ Installed to $(PREFIX)/bin/$(TARGET)\033[0m"

# ─── Uninstall from System ───────────────────────────────────────────────────
.PHONY: uninstall
uninstall:
	rm -f $(PREFIX)/bin/$(TARGET)
	@echo "  \033[1;32m✓ Uninstalled $(TARGET)\033[0m"

# ─── Header Dependencies ─────────────────────────────────────────────────────
# All object files depend on all headers. In a larger project, we'd use
# GCC's -MMD flag to auto-generate fine-grained dependency files.
HEADERS = $(wildcard $(INC_DIR)/*.h)
$(OBJECTS): $(HEADERS)
