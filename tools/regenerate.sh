#!/bin/bash
# PS2 program + corrected function maps -> generated/ (PS2Recomp's C++), which tools/lean_all.py makes lean. The uncorrected maps are in build/map1.
set -e; cd ~/kh2-3ds; python3 -I tools/fix_map.py build/map1 build/map2 > build/fix_map.log; tail -6 build/fix_map.log | cut -c1-200
O="gumibattle gumimenu movie shop title"; cp build/map2/main.csv build/functions.csv; for s in $O; do cp build/map2/ovl_$s.csv build/ovl/$s/f.csv; done
for m in main main_stubs ovl_gumibattle ovl_gumimenu ovl_movie ovl_shop ovl_title; do rm -rf generated/$m; mkdir -p generated/$m; done
P=build/ps2recomp/ps2xRecomp/ps2_recomp; $P tools/kh2fm.toml > build/recomp_main.log 2>&1; tools/real_lib.sh; for s in $O; do $P build/ovl/$s/c.toml > build/recomp_$s.log 2>&1; done
grep -h "\[error\]\|unresolved" build/recomp_*.log | cut -c1-160 || true
python3 -I tools/fix_ops.py; python3 -I tools/fix_jr.py; python3 -I tools/hw_scan.py fix; python3 -I tools/check_tables.py
