#!/bin/sh
# Separate entry points keep symbolic table lookups local to each proof.
set -eu
cd "$(dirname "$0")/.."
cbmc --version

check() {
    echo "Composition: $1"
    cbmc -Iinclude -Isrc verify/compose_cbmc.c --function "$1" \
        --unwind "$2" --unwinding-assertions --drop-unused-functions --slice-formula \
        --bounds-check --pointer-check --signed-overflow-check \
        --unsigned-overflow-check --conversion-check \
        --div-by-zero-check --undefined-shift-check
}

# Include the appended key and the loop exit (SK_LONGEST + 2).
check main 3
check check_nucleus 9
check check_shape 3
check check_horns 6
check check_transfer 4
check check_double_o 6
check check_long 9
