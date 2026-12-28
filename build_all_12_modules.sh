#!/usr/bin/env bash
set -e
export PSPDEV=/usr/local/pspdev
export PATH=$PATH:$PSPDEV/bin
ROOT="$(cd "$(dirname "$0")" && pwd)"
echo "=== Starte Gesamt-Build aller 12 Module der PSP-1000 32MB Ultimate Suite ==="
for mk in $(find "$ROOT" -maxdepth 3 -name "Makefile" | sort); do
    d="$(dirname "$mk")"
    echo "-> Baue: ${d#$ROOT/}"
    (cd "$d" && make -j$(nproc))
done
echo "=== ALLE 12 MODULE ERFOLGREICH KOMPILIERT! ==="
