# scripts/kicad

Python helpers that draw the first draft of a Bionic board: the schematic, an unrouted PCB,
the `<chip>_bionic.toml` and a 3D model of the CPU. After the first draft, the board is
edited in KiCad, and its KiCad files are the record. Each module's comments give the details.

## Drafting

| Module | What it does |
|---|---|
| `symbol.py` | Draws the CPU symbol from its pin lists. |
| `schematic.py` | Draws the schematic, with the parts every board shares: J1/J2, the ID EEPROM, the LED and the bypass capacitors. |
| `pcb.py` | Makes the PCB: the standard outline, stackup, rules and planes, with every footprint from the netlist. |
| `bionic_toml.py` | Writes `<chip>_bionic.toml` from the netlist, and prints the Teensy pin to net table. |
| `sexp.py` | Reads and writes KiCad files. |

## Finishing

| Module | What it does |
|---|---|
| `bypass.py` | Keeps each supply pin fed through its bypass capacitor while routing. |
| `stitch.py` | Joins loose GND pour pieces to the main pour with vias. |
| `straighten_tracks.py` | Cleans up routed tracks: straight and 45° runs, no tiny jogs, tracks ending on pad centres. `python3 -m unittest test_straighten_tracks` runs its tests. |
| `align_silk.py` | Lines up the reference labels and moves those that overlap pads or the edge. |

## Chip models

| Module | What it does |
|---|---|
| `qfp_footprint.py` | Makes a QFP footprint from the package drawing, with long pads for hand soldering. |
| `qfp_step.py` | Makes a 3D model of a QFP with its top marking. Run it with build123d's Python, `~/.venvs/cad/bin/python`. |
| `photo_measure.py` | Measures a QFP from a top-down photo, for `qfp_step.py`. Runs with KiCad's Python. |

## A board script

```python
import sys
sys.path.insert(0, 'scripts/kicad')
from symbol import CpuSymbol
from schematic import Schematic

cpu = CpuSymbol('MC9S12DG128', 112, LEFT, RIGHT, TOP, BOTTOM, HIDDEN,
                footprint='bionic:LQFP-112_20x20mm_P0.65mm')
s = Schematic('bionic-mc9s12d')
s.place(s.add_cpu(cpu), 'U1', cpu.name, 48.26, 40.64, 0, cpu.footprint)
s.supply_rows('U1', cpu)                     # VDD pins to VCC, VSS pins to GND
s.label_pins('U1', cpu, LABELS, SHAPES)      # global labels; the rest no-connect
s.connectors(TEENSY, SHAPES)                 # {'P10': 'AD0', ...}
s.id_eeprom()
s.led_and_flags()
s.cap_row(['22u'] + ['0.1u'] * 6)
s.write('schematics/mc9s12d/bionic-mc9s12d.kicad_sch', 'BionicMC9S12D', '2026-10-18')
```

Then, in the board directory:

1. Write `cpu.kicad_sym`, and copy the libraries and the `.kicad_pro` from a neighbouring board.
2. Check that `kicad-cli sch erc` is clean.
3. Export the netlist, and compare `bionic_toml.py map` with the board's column in the Bionic
   Connector sheet.
4. Make the PCB with `pcb.new_board()`, and place the rest of the parts in KiCad.
5. Write `<chip>_bionic.toml` with `bionic_toml.write()`.

## Routing

Route only after the placement is agreed. Bypass capacitors sit at their supply pins, and no
part goes on the back between J1 and J2, where it can't be soldered. Power tracks are 0.3 mm,
and signal tracks 0.15 mm.

After routing, run `straighten_tracks.py` and `align_silk.py` with KiCad closed, then check
that DRC with schematic parity is clean.
