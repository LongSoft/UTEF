# SPDX-License-Identifier: BSD-2-Clause
# make             builds build/utef-check and build/libutef.a
# make test        runs the unit tests and compares the names with the schema
# make test-all    runs them in each kind of build, and compiles the headers as C++
# make lint        compiles each file and the public header with all warnings as errors, and looks at the names
# make analyze     runs clang's static analyzer
# make fuzz        builds build/fuzz, which needs a clang with libFuzzer: make fuzz FUZZ_CC=/path/to/clang
# make names       writes src/names.c and src/names.h again after a change of the schema

CC ?= cc
CXX ?= c++
AR ?= ar
PYTHON ?= python3
FUZZ_CC ?= /opt/homebrew/opt/llvm/bin/clang
CFLAGS ?= -O2 -g
SCHEMA = ../schema/utef.schema.json
EXAMPLES = ../examples
BUILD = build

# Whether the compiler knows an option
takes = $(shell echo 'int x;' | $(1) $(2) -Werror -x c -fsyntax-only - >/dev/null 2>&1 && echo $(2))

# Checks of bounds while the program runs. Apple's clang has them, and make BOUNDS= builds without them
BOUNDS := $(call takes,$(CC),-fbounds-safety)
WARNINGS = -Wall -Wextra -Wpedantic -Wconversion -Wshadow -Wstrict-prototypes
NULLS := $(call takes,$(CC),-Wnullability-completeness) $(call takes,$(CC),-Wnullable-to-nonnull-conversion)
FLAGS = -std=c99 $(WARNINGS) $(NULLS) $(CFLAGS)
SANITIZERS = -fsanitize=address,undefined -fno-sanitize-recover=undefined
# GCC's sanitizer gets far too slow if it also looks for the use of a variable whose function has returned
CALM := $(shell $(CC) -dM -E -x c /dev/null | grep -q __clang__ || echo ASAN_OPTIONS=detect_stack_use_after_return=0)

LIBRARY = $(wildcard src/*.c)
COMMAND = $(wildcard check/*.c)
TESTS = $(wildcard tests/test*.c)
HEADERS = $(wildcard *.h src/*.h check/*.h tests/*.h)

all: $(BUILD)/utef-check $(BUILD)/libutef.a

$(BUILD)/%.o: %.c $(HEADERS) Makefile
	@mkdir -p $(dir $@)
	$(CC) $(FLAGS) $(BOUNDS) -c $< -o $@

$(BUILD)/libutef.a: $(LIBRARY:%.c=$(BUILD)/%.o)
	@rm -f $@
	$(AR) rcs $@ $^

$(BUILD)/utef-check: $(COMMAND:%.c=$(BUILD)/%.o) $(BUILD)/libutef.a
	$(CC) $(CFLAGS) $(BOUNDS) $^ -o $@

$(BUILD)/test: $(TESTS:%.c=$(BUILD)/%.o) $(BUILD)/libutef.a
	$(CC) $(CFLAGS) $(BOUNDS) $^ -o $@

test: $(BUILD)/test $(BUILD)/utef-check check-names
	$(BUILD)/test
	$(PYTHON) -I ../tests/commands.py $(BUILD)/utef-check

# The other two builds, each in one step and in a folder of its own
$(BUILD)/plain/test: $(TESTS) $(LIBRARY) $(HEADERS) Makefile
	@mkdir -p $(BUILD)/plain
	$(CC) $(FLAGS) $(TESTS) $(LIBRARY) -o $@

$(BUILD)/plain/utef-check: $(COMMAND) $(LIBRARY) $(HEADERS) Makefile
	@mkdir -p $(BUILD)/plain
	$(CC) $(FLAGS) $(COMMAND) $(LIBRARY) -o $@

$(BUILD)/sanitized/test: $(TESTS) $(LIBRARY) $(HEADERS) Makefile
	@mkdir -p $(BUILD)/sanitized
	$(CC) $(FLAGS) $(SANITIZERS) $(TESTS) $(LIBRARY) -o $@

$(BUILD)/sanitized/utef-check: $(COMMAND) $(LIBRARY) $(HEADERS) Makefile
	@mkdir -p $(BUILD)/sanitized
	$(CC) $(FLAGS) $(SANITIZERS) $(COMMAND) $(LIBRARY) -o $@

test-all: test $(BUILD)/plain/test $(BUILD)/plain/utef-check $(BUILD)/sanitized/test $(BUILD)/sanitized/utef-check \
		check-cpp
	$(BUILD)/plain/test
	$(PYTHON) -I ../tests/commands.py $(BUILD)/plain/utef-check
	$(CALM) $(BUILD)/sanitized/test
	$(CALM) $(PYTHON) -I ../tests/commands.py $(BUILD)/sanitized/utef-check

check-names:
	$(PYTHON) -I make_names.py --check $(SCHEMA) src

names:
	$(PYTHON) -I make_names.py $(SCHEMA) src

# The headers have to be good for C++ too, alone and with the library behind them. The files could be C++ as well
check-cpp: $(BUILD)/libutef.a tests/cpp.cpp
	$(CXX) -std=c++11 -Wall -Wextra -Wpedantic -Werror tests/cpp.cpp $(BUILD)/libutef.a -o $(BUILD)/cpp
	$(BUILD)/cpp
	@for file in utef.h src/*.h check/*.h $(LIBRARY) $(COMMAND); do \
		$(CXX) -std=c++11 -Wall -Wextra -Wno-unused-function -Werror -x c++ -fsyntax-only $$file || exit 1; \
	done

lint: $(BUILD)/libutef.a
	@for file in utef.h $(LIBRARY) $(COMMAND) $(TESTS) tests/fuzz.c; do \
		$(CC) -std=c99 $(WARNINGS) $(NULLS) $(BOUNDS) -Werror -x c -fsyntax-only $$file || exit 1; \
		$(CC) -std=c99 $(WARNINGS) $(NULLS) -Werror -x c -fsyntax-only $$file || exit 1; \
	done
	@! nm -g $(BUILD)/libutef.a | grep ' [A-TV-Z] ' | grep -v ' _*utef_' || (echo 'Names without utef_' && exit 1)
	@echo 'No warnings, and all names begin with utef_'

analyze:
	@for file in $(LIBRARY) $(COMMAND) $(TESTS) tests/fuzz.c; do \
		$(CC) -std=c99 $(BOUNDS) --analyze -Xanalyzer -analyzer-output=text -Xanalyzer -analyzer-werror $$file || exit 1; \
	done
	@echo 'The analyzer found nothing'

fuzz: $(BUILD)/fuzz

$(BUILD)/fuzz: tests/fuzz.c $(LIBRARY) $(HEADERS) Makefile
	@mkdir -p $(BUILD)
	$(FUZZ_CC) -std=c99 -O1 -g -fsanitize=fuzzer,address,undefined -fno-sanitize-recover=undefined \
		tests/fuzz.c $(LIBRARY) -o $@

clean:
	rm -rf $(BUILD)

.PHONY: all test test-all check-names names check-cpp lint analyze fuzz clean
