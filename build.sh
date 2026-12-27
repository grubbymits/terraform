#!/bin/sh

CXX_FLAGS="-std=c++20 -Wno-unknown-attributes"
mkdir -p build
clang++ $CXX_FLAGS -I. lib/noise/tileable2d.cc test/noise/tileable.cc -o build/test
