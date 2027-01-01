#include <inttypes.h>
#include <stdio.h>
#include <string.h>
#include "ffp.hpp"

// Compute each line of arith_ffp.golden again, from its operands:
//     ./arith_ffp < arith_ffp.golden
int main() {
    char line[80];
    while (fgets(line, sizeof(line), stdin)) {
        char name[8], digits[9];
        uint32_t a, b;
        char op;
        if (sscanf(line, "%8" SCNx32 " %c %8" SCNx32, &a, &op, &b) == 3) {
            if (strchr("<=>", op)) {
                const auto r = fcmp(a, b);
                op = r < 0 ? '<' : r > 0 ? '>' : '=';
                printf("%08" PRIX32 " %c %08" PRIX32 "\n", a, op, b);
            } else {
                const auto r = op == '+'   ? fadd(a, b)
                               : op == '-' ? fsub(a, b)
                               : op == '*' ? fmul(a, b)
                                           : fdiv(a, b);
                printf("%08" PRIX32 " %c %08" PRIX32 " = %08" PRIX32 "\n", a,
                        op, b, r);
            }
        } else if (sscanf(line, "%7s %8s", name, digits) == 2 &&
                   sscanf(digits, "%" SCNx32, &a) == 1) {
            if (strcmp(name, "int") == 0) {
                printf("int %s = %04X\n", digits, uint16_t(fixi(a)));
            } else {
                const auto r = strcmp(name, "long") == 0 ? uint32_t(fixl(a))
                               : strlen(digits) == 4     ? flti(a)
                                                         : fltl(a);
                printf("%s %s = %08" PRIX32 "\n", name, digits, r);
            }
        } else {
            fprintf(stderr, "? %s", line);
            return 1;
        }
    }
    return 0;
}

// Local Variables:
// mode: c++
// c-basic-offset: 4
// tab-width: 4
// End:
// vim: set ft=cpp et ts=4 sw=4:
