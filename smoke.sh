#!/bin/sh
set -eu
./taskmanager --snapshot | grep '^END$'
python3 -m unittest -v test_engine test_v4 test_upgrade
