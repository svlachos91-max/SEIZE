#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# Usage: ./build.sh [--no-ble] [--release X.Y.Z] [--host | --web | --rfm1]
set -e
cd "$(dirname "$0")"
[ -f app/samples.inc ] || python3 tools/make_samples.py
[ -f app/demo.inc ] || sh tools/make_demo.sh
exec "${PYTHON:-python3}" base/tools/build.py app "$@"
