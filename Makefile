CC        ?= gcc
PKG_CONFIG ?= pkg-config
WINDRES   ?= windres

BUILD_DIR := build
CFLAGS    ?= -std=c99 -O2 -Wall -Wextra -Wpedantic -Werror -Iinclude
GUI_LDFLAGS ?=

EXE :=
IS_WINDOWS := 0
ifeq ($(OS),Windows_NT)
  EXE := .exe
  IS_WINDOWS := 1
endif

CLI_BIN  := $(BUILD_DIR)/qm_cli$(EXE)
GUI_BIN  := $(BUILD_DIR)/qm_gui$(EXE)
TEST_BIN := $(BUILD_DIR)/test_qm$(EXE)
SAN_BIN  := $(BUILD_DIR)/test_qm_san$(EXE)

GTK_CFLAGS := $(shell $(PKG_CONFIG) --cflags gtk+-3.0 2>/dev/null)
GTK_LIBS   := $(shell $(PKG_CONFIG) --libs gtk+-3.0 2>/dev/null)

APP_RES :=
ifeq ($(IS_WINDOWS),1)
  APP_RES := $(BUILD_DIR)/app.res
endif

.PHONY: all cli gui test sanitize clean

all: cli gui

$(BUILD_DIR):
	mkdir -p $(BUILD_DIR)

cli: $(CLI_BIN)

$(CLI_BIN): src/qm_core.c src/main_cli.c include/qm_core.h | $(BUILD_DIR)
	$(CC) $(CFLAGS) src/qm_core.c src/main_cli.c -o $@

ifeq ($(IS_WINDOWS),1)
$(APP_RES): assets/app.rc assets/app.ico | $(BUILD_DIR)
	$(WINDRES) -I assets assets/app.rc -O coff -o $@
endif

gui: $(GUI_BIN)

$(GUI_BIN): src/qm_core.c src/main_gui.c include/qm_core.h $(APP_RES) | $(BUILD_DIR)
	@test -n "$(GTK_LIBS)" || (echo "Error: gtk+-3.0 not found via $(PKG_CONFIG)" && exit 1)
	$(CC) $(CFLAGS) $(GTK_CFLAGS) src/qm_core.c src/main_gui.c $(APP_RES) -o $@ $(GTK_LIBS) $(GUI_LDFLAGS)

test: $(TEST_BIN) $(CLI_BIN)
	./$(TEST_BIN)
	@printf '4\n4,8,10,11,12,15\ny\n9,14\n' | ./$(CLI_BIN) | grep -q "BC'D'"
	@if printf '' | ./$(CLI_BIN) >/dev/null 2>&1; then echo "ERROR: expected non-zero on EOF" >&2; exit 1; fi
	@echo "CLI smoke tests passed."

$(TEST_BIN): src/qm_core.c tests/test_qm.c include/qm_core.h | $(BUILD_DIR)
	$(CC) $(CFLAGS) src/qm_core.c tests/test_qm.c -o $@

sanitize: src/qm_core.c tests/test_qm.c include/qm_core.h | $(BUILD_DIR)
	$(CC) -std=c99 -O1 -g -Wall -Wextra -Wpedantic -Werror -fsanitize=address,undefined -fno-omit-frame-pointer -Iinclude src/qm_core.c tests/test_qm.c -o $(SAN_BIN)
	./$(SAN_BIN)

clean:
	rm -rf $(BUILD_DIR)
