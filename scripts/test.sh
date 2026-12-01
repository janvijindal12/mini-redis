#!/bin/bash

set -e

CXX="${CXX:-clang++}"
SDK_PATH="${SDK_PATH:-/Library/Developer/CommandLineTools/SDKs/MacOSX26.5.sdk}"
FLAGS=(-std=c++17 -Wall -Wextra -Wpedantic -isysroot "$SDK_PATH" -Isrc)

mkdir -p build

echo "Building storage tests..."
"$CXX" "${FLAGS[@]}" tests/storage_test.cpp src/Storage.cpp -o build/storage_test

echo "Building command tests..."
"$CXX" "${FLAGS[@]}" tests/command_test.cpp src/CommandHandler.cpp src/Storage.cpp -o build/command_test

echo "Building TCP server..."
"$CXX" "${FLAGS[@]}" src/server_main.cpp src/CommandHandler.cpp src/Storage.cpp -o build/mini-redis-server

echo "Running storage tests..."
./build/storage_test

echo "Running command tests..."
./build/command_test

echo "Running TCP integration tests..."
python3 tests/tcp_test.py

echo "All test suites passed."
