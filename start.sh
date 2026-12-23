#!/usr/bin/env bash
set -eu
cd "$(dirname "$0")"
for cmd in python3 g++ make; do
    command -v "$cmd" >/dev/null || { echo "Missing $cmd. On Ubuntu run sudo apt install build-essential python3"; exit 1; }
done
python3 -c 'import sys;sys.exit(0 if sys.version_info >= (3,9) else "Requires Python >= 3.9")'
make -j2 app
