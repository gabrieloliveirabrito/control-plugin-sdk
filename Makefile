
CXX := x86_64-w64-mingw32-g++

SDK_DIR := src
CPPFLAGS := -Iinclude -I$(SDK_DIR)

CXXFLAGS := -O2 -Wall -Wextra \
            -static-libgcc -static-libstdc++

TARGET := ControkPluginSDK.dll
SOURCES := $(shell find src -type f -name '*.cpp')

.PHONY: all mingw cmake install clean

all: mingw

mingw:
	$(CXX) -shared $(CPPFLAGS) $(CXXFLAGS) $(SOURCES) -o $(TARGET)

cmake:
	cmake -B build -G Ninja \
		-DCMAKE_TOOLCHAIN_FILE=mingw-toolchain.cmake \
		-DCMAKE_BUILD_TYPE=Release
	cmake --build build

clean:
	rm -rf build $(TARGET)