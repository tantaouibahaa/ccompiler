CC      ?= cc
CFLAGS  ?= -O2 -g
WARN    := -std=c11 -Wall -Wextra -Wpedantic -Wshadow -Wno-unused-parameter
CPPFLAGS := -D_DEFAULT_SOURCE -D_DARWIN_C_SOURCE -I./include
SANFLAGS := -O1 -g -fsanitize=address,undefined -fno-sanitize-recover=undefined -fno-omit-frame-pointer

SRC := src/main.c \
       src/common/common.c \
       src/tokenizer/tokenizer.c \
       src/parser/parser.c \
       src/semantic/types.c \
       src/semantic/semantic.c \
       src/codegen/codegen.c
HDR := $(wildcard include/*/*.h)

BUILD   := build
OBJ     := $(SRC:%.c=$(BUILD)/obj/%.o)
SAN_OBJ := $(SRC:%.c=$(BUILD)/san/%.o)

TARGET  := ccompiler
SAN     := $(BUILD)/ccompiler-san

.PHONY: all clean check test test-run test-errors test-examples showcase

all: $(TARGET)

$(TARGET): $(OBJ)
	$(CC) $(CFLAGS) -o $@ $^

$(BUILD)/obj/%.o: %.c $(HDR)
	@mkdir -p $(dir $@)
	$(CC) $(CPPFLAGS) $(WARN) $(CFLAGS) -c -o $@ $<

# The same compiler built with AddressSanitizer + UndefinedBehaviorSanitizer.
$(SAN): $(SAN_OBJ)
	$(CC) $(SANFLAGS) -o $@ $^

$(BUILD)/san/%.o: %.c $(HDR)
	@mkdir -p $(dir $@)
	$(CC) $(CPPFLAGS) $(WARN) $(SANFLAGS) -c -o $@ $<

# Full verification: every test runs against the sanitized compiler.
check: $(TARGET) $(SAN)
	@CCOMPILER=$(SAN) tests/run_tests.sh

test: check

test-run: $(SAN)
	@CCOMPILER=$(SAN) tests/run_tests.sh run

test-errors: $(SAN)
	@CCOMPILER=$(SAN) tests/run_tests.sh errors

test-examples: $(SAN)
	@CCOMPILER=$(SAN) tests/run_tests.sh examples

showcase: $(TARGET)
	@mkdir -p $(BUILD)
	./$(TARGET) examples/nqueens.c -o $(BUILD)/nqueens && ./$(BUILD)/nqueens | tail -12
	./$(TARGET) examples/brainfuck.c -o $(BUILD)/brainfuck && ./$(BUILD)/brainfuck | head -3

clean:
	rm -rf $(BUILD) $(TARGET) *.ll a.out
