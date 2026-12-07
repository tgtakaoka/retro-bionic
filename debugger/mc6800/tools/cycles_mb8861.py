"""MB8861 on the MC6800 or MC6802 board: cycles_mc6800.py with mb8861.txt, for scripts/record-cycles.py."""
import os

from script_loader import load_script

_base = load_script(
    'cycles_mc6800', os.path.join(os.path.dirname(os.path.abspath(__file__)),
                                  'cycles_mc6800.py'))
_base.define(globals(), 'mb8861', ('MB8861', 'MB8870'), internal=0x80)
