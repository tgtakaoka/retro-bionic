# Reference programs

The [shared samples](../../docs/samples.md#the-programs) in C, C++ and BASIC, for a PC. They
show what the ports on real chips should print.

| File | What it is |
|---|---|
| `mandelbrot.c` | The integer Mandelbrot that the CPU ports follow |
| `fmandel.cpp` | The floating-point one |
| `mandelbrot.golden`, `fmandel.golden` | The pictures they draw, which the tests compare a chip's output with |
| `imandel.c`, `fmandel.c`, `dmandel.c` | The same in K&R C, 16-bit integers, `float` and `double`, for the compilers of the [operating systems](../../docs/operating-systems.md) |
| `mandelbrot.bas`, `fmandel.bas` | The BASIC programs they come from |
| `add`, `sub`, `mul`, `div`, `neg`, `shift` | 16-bit operations as subroutines, with the flags a CPU sets; each `.cpp` prints some results |
| `mandelbrot-cpp.cpp` | The integer Mandelbrot on those subroutines |
| `ffp.hpp` | Our own [fast floating point](../../docs/samples.md#fast-floating-point), which the CPUs' `ffp.asm` follow |
| `fmandel_ffp.cpp` | The floating-point Mandelbrot on it |
| `arith_ffp.cpp` | Every routine of it on the operands in `arith_ffp.golden` |
| `arith_ffp.golden` | What the `arith_ffp` samples must print: floats as the hex of their bits |
| `arith_ffp.py` | Makes that file, with exact fractions |
| `nodiv_mandel.c` | The integer Mandelbrot without the division |

`make` builds them with the host's C and C++ compilers; run `./mandelbrot`.
`make check` tests `ffp.hpp` against the golden files.
