# Invoke from the repository root: make -f doglink/Makefile
BUILD ?= build/doglink
DLOS_CXX ?= g++
DLOS_CC ?= gcc
MODEL_PATH ?= /res/model.gguf
PROMPT ?= Hello from DoglinkOS

CXXFLAGS := -std=c++17 -O3 -march=x86-64 -mno-red-zone -fno-pie \
    -fno-exceptions -fno-rtti -fno-threadsafe-statics -fno-use-cxa-atexit \
    -fno-stack-protector -fno-unwind-tables -fno-asynchronous-unwind-tables \
    -ffunction-sections -fdata-sections -Isrc
CFLAGS := -O3 -march=x86-64 -mno-red-zone -fno-pie -ffreestanding -fno-builtin \
    -fno-stack-protector -fno-unwind-tables -fno-asynchronous-unwind-tables \
    -ffunction-sections -fdata-sections
LDFLAGS := -nostdlib -static -no-pie -Wl,--gc-sections,--build-id=none,-e,_start
objects := $(addprefix $(BUILD)/,start.o main.o stdio.o cxx_support.o memory.o math_compat.o)

.PHONY: all FORCE
all: $(BUILD)/swllm-doglink

$(BUILD):
	mkdir -p "$@"

$(BUILD)/main.o: CPPFLAGS += -DSWLLM_DLOS_MODEL_PATH='"$(MODEL_PATH)"' -DSWLLM_DLOS_PROMPT='"$(PROMPT)"'
$(BUILD)/main.o: FORCE

$(BUILD)/%.o: doglink/%.cpp | $(BUILD)
	$(DLOS_CXX) -DDLOS_FREESTANDING=1 $(CPPFLAGS) $(CXXFLAGS) -MMD -MP -c "$<" -o "$@"

$(BUILD)/%.o: doglink/%.c | $(BUILD)
	$(DLOS_CC) $(CFLAGS) -MMD -MP -c "$<" -o "$@"

$(BUILD)/start.o: doglink/start.S | $(BUILD)
	$(DLOS_CC) -c "$<" -o "$@"

$(BUILD)/swllm-doglink: $(objects)
	$(DLOS_CXX) $(LDFLAGS) -o "$@" $(objects) -lstdc++ -lgcc

-include $(objects:.o=.d)
