// SPDX-License-Identifier: AGPL-3.0-or-later
#include <stdio.h>
#include "../patterns.h"

int main(void) {
    const char *keys[] = {"15-MoveFocus.wav", "2-ButtonAndSelectBox.wav", "4-Back.wav"};
    puts("[");
    for (int c = SND_ORIGINAL; c <= SND_OFF; c++) {
        printf("%s[", c ? "," : "");
        for (int vol = SND_VOL_MIN; vol <= SND_VOL_MAX; vol += 10) {
            printf("%s[", vol == SND_VOL_MIN ? "" : ",");
            for (int k = 0; k < 3; k++) {
                const snd_pattern *p = NULL;
                int action = snd_decide(c, vol, keys[k], 0, &p);
                if (action == SND_PASS) p = &SND_STOCK.p[k];
                printf("%s[", k ? "," : "");
                for (int i = 0; p && i < p->count; i++) {
                    const snd_note *n = &p->n[i];
                    printf("%s[%u,%d,%u]", i ? "," : "", n->hz, snd_duty(n->duty, vol), n->ms);
                }
                printf("]");
            }
            printf("]");
        }
        puts("]");
    }
    puts("]");
}
