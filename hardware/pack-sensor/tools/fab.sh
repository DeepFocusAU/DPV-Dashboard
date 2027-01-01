rm -rf jlc; mkdir -p jlc/gerber
kicad-cli pcb export gerbers --no-protel-ext --subtract-soldermask --use-drill-file-origin -l F.Cu,B.Cu,F.Paste,F.SilkS,B.SilkS,F.Mask,B.Mask,Edge.Cuts -o jlc/gerber/ pack-sensor.kicad_pcb
kicad-cli pcb export drill --drill-origin plot --excellon-separate-th -o jlc/gerber/ pack-sensor.kicad_pcb
python3 tools/fab.py pack-sensor.kicad_pcb jlc
kicad-cli sch export pdf -o review/schematic.pdf pack-sensor.kicad_sch
