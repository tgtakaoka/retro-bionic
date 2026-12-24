# A 3.3 V base board (planned)

Not built yet. The base board runs its CPU at 5 V, which destroys a 3.3 V CPU. A second base
board would supply 3.3 V instead, for chips such as the `MC68040FE25V` and Toshiba's
`TMP92CM22FG` and `TMP91C829F`. This page is its design.

## What changes

- **Level shifters.** The five `TXS0108E`s stay, with 3.3 V on both sides. They no longer
  translate, but they protect the Teensy's pins.
- **Bus holders.** The `SN74ACT1071` works only at 5 V. The bus-hold inputs of `74LVCH244A`
  chips do the same job at 3.3 V. One input is too weak to hold a line low against the level
  shifter's pull-ups, 75 µA against 125 µA, so each of the 16 data lines gets four, from
  eight chips.
- **Power.** The Teensy's 3.3 V pin supplies 250 mA, too little for a large CPU, so the
  CPU's side has a regulator of its own, from the USB supply. It is set slightly above the
  Teensy's 3.3 V, as the level shifters require.
- **Target boards.** Each 3.3 V CPU gets a new target board. Its identity EEPROM is the same
  part, which works from 1.8 V.

## Keeping the wrong board out

A 3.3 V CPU must never reach the 5 V base. Four of the socket's 48 positions, `E0` to `E3`,
are unused: no target board has pins there. The 3.3 V boards take their power through two of
these, and each base has plugs in the positions of the other's power pins:

| Socket position | 5 V base | 3.3 V base |
|---|---|---|
| 24, 25 (`VCC`) | 5 V | **plugged** |
| 19, 30 (`E2`, `E3`) | **plugged** | 3.3 V |

A 5 V target board has pins at 24 and 25, so the plugs keep it out of the 3.3 V base, and a 3.3 V
target board has pins at `E2` and `E3`, so they keep it out of the 5 V base. Even without the
plugs, a 3.3 V target board has no pin that touches 5 V. Existing boards need no change, only two
plugs in the base.
