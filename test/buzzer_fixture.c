#include <stdbool.h>
#include <string.h>

int buzzer_play(unsigned int id, const char *wav, bool sync, unsigned int count) {
    return id == 7 && !strcmp(wav, "warning.wav") && sync && count == 3 ? 42 : -1;
}

int gs_buzzer_playback(void *buzzer, unsigned int hz, unsigned int duty, int ms) {
    return !buzzer && hz == 440 && duty == 25 && ms == 80 ? 43 : -1;
}

#ifndef NO_MANAGER
void *_ZN13BuzzerManager11getInstanceEv(void) { return NULL; }
int _ZN13BuzzerManager8playBackEiii(void *self, int hz, int duty, int ms) {
    (void)self; (void)hz; (void)duty; (void)ms;
    return 0;
}
#endif
