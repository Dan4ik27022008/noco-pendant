#!/bin/sh
# Builds the host-side crab simulator (no Pico SDK needed).
set -e
cd "$(dirname "$0")"
ROOT=../..
g++ -std=c++20 -O1 -Wall -Wextra -I. -I$ROOT/faces/base "-I$ROOT/faces/claude crab" \
    sim.cpp "$ROOT/faces/claude crab/CrabFace.cpp" -o sim
