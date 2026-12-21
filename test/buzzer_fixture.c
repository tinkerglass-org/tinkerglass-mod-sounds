// SPDX-License-Identifier: AGPL-3.0-or-later
#include <stdbool.h>
#include <string.h>

int buzzer_play(unsigned int id, const char *wav, bool sync, unsigned int count) {
    if (!strcmp(wav, "4-Back.wav")) return count ? 46 : 47;
    if (!strcmp(wav, "13-Connected.wav") && !count) return 44;
    if (!strcmp(wav, "warning.wav") && !count) return 45;
    return id == 7 && !strcmp(wav, "warning.wav") && sync && count == 3 ? 42 : -1;
}

int gs_buzzer_playback(void *buzzer, unsigned int hz, unsigned int duty, int ms) {
    return !buzzer && hz == 440 && duty == 25 && ms == 80 ? 43 : -1;
}

#ifndef NO_MANAGER
#include <assert.h>
#include <unistd.h>
int note_fd;
int pause_fd = -1;
void *_ZN13BuzzerManager11getInstanceEv(void) {
#ifdef NULL_MANAGER
    return NULL;
#else
    return &note_fd;
#endif
}
int _ZN13BuzzerManager8playBackEiii(void *self, int hz, int duty, int ms) {
    assert(self == &note_fd);
    int note[] = { hz, duty, ms };
    int gate = __atomic_exchange_n(&pause_fd, -1, __ATOMIC_ACQ_REL);
    assert(write(note_fd, note, sizeof note) == sizeof note);
    if (gate >= 0) {
        char resume;
        assert(read(gate, &resume, 1) == 1);
    }
    return 0;
}
#endif
