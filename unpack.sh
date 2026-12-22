#!/bin/sh
set -eu
cd "$(dirname "$0")"
if [ ! -f assets/.ready ] || [ ! -f assets/menu/f0240.jpg ]; then
    for part in 00 01 02 03 04 05 06 07; do
        test -s "packs/vault.part$part" || { echo "Missing asset part $part" >&2; exit 1; }
    done
    cat packs/vault.part0[0-7] | tar -xzf -
    touch assets/.ready
fi
