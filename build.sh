#!/bin/sh
# Builds srecoil.dll and Srecoil.esp in this folder. Needs clang, lld, llvm-dlltool and Python 3
set -e
cd "$(dirname "$0")"
llvm-dlltool -m i386 -k -d k32.def -l k32.lib
clang --target=i686-pc-windows-msvc -std=c++17 -O2 -fms-extensions -fno-exceptions -fno-rtti -fno-threadsafe-statics -mno-sse2 -mfpmath=387 -fno-builtin -fno-stack-protector -Wall -Wno-unused -c srecoil.cpp -o srecoil.obj
lld-link /dll /nodefaultlib /entry:DllMain@12 /out:srecoil.dll srecoil.obj k32.lib /subsystem:windows
python3 make_esp.py Srecoil.esp
echo "Done: srecoil.dll and Srecoil.esp"
