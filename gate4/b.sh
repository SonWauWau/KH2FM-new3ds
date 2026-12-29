#!/bin/bash
# builds the PC program (fast); prints the errors and fails if it did not work
cd ~/kh2-3ds; FAST=1 python3 gate4/build.py > build/x_build2.log 2>&1; R=$?; if [ $R != 0 ] || grep -q "error:\|undefined reference" build/x_build2.log; then grep -m8 "error:\|undefined reference" build/x_build2.log | cut -c1-240; echo "NOT BUILT ($R)"; exit 1; fi; echo built
