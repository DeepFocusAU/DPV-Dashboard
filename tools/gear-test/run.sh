#!/bin/sh
# Tests on a PC how the sender reads the DPV's gear. Needs g++.
cd "$(dirname "$0")" || exit 1
out=$(mktemp -d)
g++ -std=c++17 -Wall -Wextra -fsanitize=address,undefined -I../../lib/DpvGear test.cpp -o "$out/test" && "$out/test"
result=$?
rm -r "$out"
exit $result
