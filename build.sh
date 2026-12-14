#!/bin/sh
# Tranquility Bass: build with fm1-base. ./build.sh [--host|--web|--release X.Y|...]
set -e
here=$(cd "$(dirname "$0")" && pwd)
cd "$here"
exec python3 base/tools/build.py app "$@"
