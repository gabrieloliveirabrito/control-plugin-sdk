
CC := x86_64-w64-mingw32-gcc
CXX := x86_64-w64-mingw32-g++
AR := x86_64-w64-mingw32-ar

SDK_DIR := src
MINHOOK_DIR := external/minhook

CPPFLAGS := -I$(SDK_DIR) \
            -I$(MINHOOK_DIR)/include \
            -DMH_STATIC \
            -DWIN32_LEAN_AND_MEAN \
            -DNOMINMAX

CXXFLAGS := -O2 -Wall -Wextra -std=c++17
CFLAGS := -O2 -Wall -Wextra -std=c11

SDK_SOURCES := $(shell find $(SDK_DIR)/SDK -type f -name '*.cpp')

MINHOOK_SOURCES := \
    $(MINHOOK_DIR)/src/buffer.c \
    $(MINHOOK_DIR)/src/hook.c \
    $(MINHOOK_DIR)/src/trampoline.c \
    $(MINHOOK_DIR)/src/hde/hde64.c

SDK_OBJECTS := $(patsubst $(SDK_DIR)/%.cpp,build/%.o,$(SDK_SOURCES))
MINHOOK_OBJECTS := $(patsubst $(MINHOOK_DIR)/src/%.c,build/minhook/%.o,$(MINHOOK_SOURCES))

STEAM_ROOT ?= $(HOME)/.local/share/Steam
CONTROL_DIR ?= $(STEAM_ROOT)/steamapps/common/Control

TARGET := libControlPluginSDK.a

.PHONY: all mingw cmake clean

all: mingw

mingw: $(TARGET)

$(TARGET): $(SDK_OBJECTS) $(MINHOOK_OBJECTS)
	$(AR) rcs $@ $^

build/%.o: $(SDK_DIR)/%.cpp
	@mkdir -p $(dir $@)
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -c $< -o $@

build/minhook/%.o: $(MINHOOK_DIR)/src/%.c
	@mkdir -p $(dir $@)
	$(CC) $(CPPFLAGS) $(CFLAGS) -I$(MINHOOK_DIR)/src -c $< -o $@

cmake:
	cmake -B build-cmake -G Ninja \
		-DCMAKE_TOOLCHAIN_FILE=$(CURDIR)/mingw-toolchain.cmake \
		-DCMAKE_BUILD_TYPE=Release
	cmake --build build-cmake

clean:
	rm -rf build build-cmake $(TARGET)
