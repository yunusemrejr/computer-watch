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

.PHONY: all clean test run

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

clean:
	rm -rf $(BUILD) $(TARGET)
