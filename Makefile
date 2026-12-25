CC      := gcc
CFLAGS  := -O2 -Wall -Wextra -Wpedantic -Wno-format-truncation -std=gnu11 -D_GNU_SOURCE $(shell pkg-config --cflags gtk+-3.0)
LDFLAGS := $(shell pkg-config --libs gtk+-3.0) -lm

TARGET  := computer-watch
BUILD   := build

SRCS := src/main.c \
        src/telemetry.c \
        src/telemetry_hw.c \
        src/telemetry_net.c \
        src/theme.c \
        src/widgets.c \
        src/ui.c \
        src/ui_tabs.c

OBJS := $(patsubst src/%.c,$(BUILD)/%.o,$(SRCS))

TEST_TARGET := $(BUILD)/test_telemetry
TEST_SRCS   := tests/test_telemetry.c src/telemetry.c src/telemetry_hw.c src/telemetry_net.c

.PHONY: all clean test run install-desktop

all: $(TARGET)

$(BUILD):
	mkdir -p $(BUILD)

$(BUILD)/%.o: src/%.c src/telemetry.h src/theme.h src/widgets.h src/ui.h | $(BUILD)
	$(CC) $(CFLAGS) -c $< -o $@

$(TARGET): $(OBJS)
	$(CC) $(OBJS) -o $(TARGET) $(LDFLAGS)

test: $(TEST_TARGET)
	./$(TEST_TARGET)

$(TEST_TARGET): $(TEST_SRCS) src/telemetry.h | $(BUILD)
	$(CC) -O2 -Wall -Wextra -std=gnu11 -D_GNU_SOURCE -Isrc $(TEST_SRCS) -o $(TEST_TARGET) -lm

run: $(TARGET)
	./$(TARGET)

install-desktop: $(TARGET)
	chmod +x run.sh
	mkdir -p "$(HOME)/.local/share/applications" "$(HOME)/.local/share/icons/hicolor/scalable/apps"
	cp assets/computer-watch.svg "$(HOME)/.local/share/icons/hicolor/scalable/apps/computer-watch.svg"
	sed "s|^Exec=.*|Exec=\"$(CURDIR)/run.sh\"|" computer-watch.desktop > "$(HOME)/.local/share/applications/computer-watch.desktop"
	chmod +x "$(HOME)/.local/share/applications/computer-watch.desktop"
	-update-desktop-database "$(HOME)/.local/share/applications" 2>/dev/null || true
	-gtk-update-icon-cache -f -t "$(HOME)/.local/share/icons/hicolor" 2>/dev/null || true

clean:
	rm -rf $(BUILD) $(TARGET)
