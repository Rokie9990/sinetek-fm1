/* SPDX-License-Identifier: MPL-2.0 */
/* La banque de samples maison, en tableau C pour le firmware. */
#include <stdio.h>
#include "import.h"
static uint8_t b[SMP_BANK];
int main(int ac, char **av)
{
    FILE *f = ac > 1 ? fopen(av[1], "wb") : 0; int i, n;
    if (!f) return 1;
    smp_house(), n = smp_bank_write(b);
    fprintf(f, "/* fabrique par tools/banque.c */\nstatic const uint8_t BANQUE[%d] = {", n);
    for (i = 0; i < n; i++) fprintf(f, "%s%d,", i % 24 ? "" : "\n", b[i]);
    fprintf(f, "\n};\n"), printf("banque : %d octets\n", n);
    return fclose(f) != 0;
}
