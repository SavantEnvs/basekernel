#!/usr/bin/env bash
#
# mayhem/build.sh — build basekernel's fuzz harnesses and functional selftest.
#
# basekernel is a bare-metal i386 kernel with no hosted build, so this compiles
# the kernel sources that parse untrusted data (diskfs, cdromfs, the block
# cache and device layer, the graphics command stream, the ELF loader) as hosted x86-64
# objects, unchanged, and links them with small stand-ins for the bare-metal
# parts (mayhem/harnesses/bk_stubs.c: allocators, printf, framebuffer) and a
# RAM block device (bk_ramdisk.c). The kernel's own libc-named functions
# (memcpy, strlen, printf...) are renamed to bk_* by the force-included
# mayhem/harnesses/bk_rename.h so they don't replace libc's / the sanitizers'.
set -euo pipefail
[ -n "${SOURCE_DATE_EPOCH:-}" ] || unset SOURCE_DATE_EPOCH

: "${SANITIZER_FLAGS=-fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer}"
: "${DEBUG_FLAGS:=-g -gdwarf-3}"
: "${CC:=clang}" ; : "${CXX:=clang++}" ; : "${LIB_FUZZING_ENGINE:=-fsanitize=fuzzer}"
: "${MAYHEM_JOBS:=$(nproc)}"
: "${COVERAGE_FLAGS=}"
: "${SRC:=/mayhem}"
export SANITIZER_FLAGS DEBUG_FLAGS CC CXX LIB_FUZZING_ENGINE MAYHEM_JOBS COVERAGE_FLAGS

cd "$SRC"
H=mayhem/harnesses
OUT=mayhem/build            # gitignored (mayhem/.gitignore)
KERNEL_SRCS="fs diskfs cdromfs device string list hash_set graphics window bitmap event_queue font loader"
KFLAGS="-std=gnu99 -ffreestanding -fno-builtin -w -Ikernel -Iinclude -I$H -include $H/bk_rename.h"

# build_set <dir> <cflags...>: kernel objects + harness support into <dir>/libbk.a
build_set() {
  local dir="$1"; shift
  mkdir -p "$dir"
  rm -f "$dir/libbk.a"
  local objs=()
  for f in $KERNEL_SRCS; do
    $CC "$@" $KFLAGS -c "kernel/$f.c" -o "$dir/k_$f.o"; objs+=("$dir/k_$f.o")
  done
  # bk_bcache.c #includes kernel/bcache.c unchanged and adds a cache reset
  for f in bk_bcache bk_ramdisk bk_walk bk_process; do
    $CC "$@" $KFLAGS -c "$H/$f.c" -o "$dir/$f.o"; objs+=("$dir/$f.o")
  done
  # stand-ins and the ISO builder use libc, not the kernel headers
  for f in bk_stubs bk_iso bk_elf; do
    $CC "$@" -std=gnu99 -c "$H/$f.c" -o "$dir/$f.o"; objs+=("$dir/$f.o")
  done
  ${AR:-ar} rcs "$dir/libbk.a" "${objs[@]}"
}

# 1) the kernel code, sanitized + coverage-instrumented, and the harnesses
FUZZ_CFLAGS="$SANITIZER_FLAGS $DEBUG_FLAGS -fsanitize=fuzzer-no-link"
# shellcheck disable=SC2086
build_set "$OUT/fuzz" $FUZZ_CFLAGS
$CXX $SANITIZER_FLAGS $DEBUG_FLAGS -c mayhem/lsan_off.cc -o "$OUT/fuzz/lsan_off.o"
$CC $SANITIZER_FLAGS $DEBUG_FLAGS -c "$STANDALONE_FUZZ_MAIN" -o "$OUT/fuzz/standalone_main.o"

for t in fuzz_diskfs fuzz_cdromfs fuzz_graphics fuzz_elf; do
  # shellcheck disable=SC2086
  $CC $FUZZ_CFLAGS $KFLAGS -c "$H/$t.c" -o "$OUT/fuzz/$t.o"
  # shellcheck disable=SC2086
  $CC $SANITIZER_FLAGS $DEBUG_FLAGS $LIB_FUZZING_ENGINE "$OUT/fuzz/$t.o" "$OUT/fuzz/libbk.a" \
      "$OUT/fuzz/lsan_off.o" -o "/mayhem/$t"
  # shellcheck disable=SC2086
  $CC $SANITIZER_FLAGS $DEBUG_FLAGS "$OUT/fuzz/standalone_main.o" "$OUT/fuzz/$t.o" "$OUT/fuzz/libbk.a" \
      "$OUT/fuzz/lsan_off.o" -o "/mayhem/$t-standalone"
done

# 2) the functional selftest, normal flags (no sanitizers)
# shellcheck disable=SC2086
build_set "$OUT/test" -O1 -g $COVERAGE_FLAGS
# shellcheck disable=SC2086
$CC -O1 -g $COVERAGE_FLAGS $KFLAGS -c "$H/selftest.c" -o "$OUT/test/selftest.o"
# shellcheck disable=SC2086
$CC -O1 -g $COVERAGE_FLAGS "$OUT/test/selftest.o" "$OUT/test/libbk.a" -o "$OUT/selftest"
# shellcheck disable=SC2086
$CC -O1 -g $KFLAGS -c "$H/gen_seeds.c" -o "$OUT/test/gen_seeds.o"
$CC -O1 -g "$OUT/test/gen_seeds.o" "$OUT/test/libbk.a" -o "$OUT/gen_seeds"
echo "build.sh: built /mayhem/fuzz_{diskfs,cdromfs,graphics,elf}(-standalone) and $OUT/selftest"
