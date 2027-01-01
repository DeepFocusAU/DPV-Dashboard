#!/bin/bash
# Needs KiCad 9 (kicad-cli and its Python) and a Python with numpy, scipy and numba.
set -e; cd "$(dirname "$0")/.."
T=${TMPDIR:-/tmp}
python3 tools/gen_sch.py . ; kicad-cli sch export netlist -o $T/n.net pack-sensor.kicad_sch
rm -f $T/u.kicad_pro; python3 tools/gen_pcb.py $T/n.net $T/u.kicad_pcb; python3 tools/pcb_io.py dump $T/u.kicad_pcb $T/u.json
python3 tools/route.py $T/u.json $T/r.json 400 ${1:-21}
python3 tools/pcb_io.py load $T/u.kicad_pcb $T/r.json pack-sensor.kicad_pcb
