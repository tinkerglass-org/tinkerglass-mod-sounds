// SPDX-License-Identifier: AGPL-3.0-or-later
#include <assert.h>
#include <poll.h>
#include "../sounds.c"

static int mute;
static int config(const char *mod, const char *key, char *out, int len) {
    (void)mod; (void)len;
    if (!mute) return 0;
    if (!strcmp(key, "sound")) { strcpy(out, "Off"); return 3; }
    if (strcmp(key, "all")) return 0;
    strcpy(out, "1");
    return 1;
}

static void logger(char level, const char *component, const char *fmt, ...) {
    (void)level; (void)component; (void)fmt;
}

static void check_stock(void) {
    assert(buzzer_play(7, "13-Connected.wav", true, 0) == 44);
    assert(buzzer_play(7, "warning.wav", true, 0) == 45);
    assert(buzzer_play(7, "warning.wav", true, 3) == 42);
    assert(buzzer_play(7, "4-Back.wav", true, 3) == 46);
}

static void check_choices(void) {
    for (int c = SND_ORIGINAL; c <= SND_OFF; c++) {
        for (int v = SND_VOL_MIN; v <= SND_VOL_MAX; v += 10) {
            const snd_pattern *p = NULL;
            assert(snd_decide(c, v, NULL, 0, &p) == SND_PASS);
            assert(snd_decide(c, v, "warning.wav", 0, &p) == SND_PASS);
            assert(snd_decide(c, v, "13-Connected.wav", 0, &p) == SND_PASS);
            for (size_t i = 0; i < sizeof SND_WAVS / sizeof *SND_WAVS; i++) {
                const char *wav = SND_WAVS[i].wav;
                assert(snd_decide(c, v, wav, 1, &p) == SND_PASS);
                if (SND_WAVS[i].kind == SND_DONE) continue;
                int action = snd_decide(c, v, wav, 0, &p);
                if (c == SND_OFF) assert(action == SND_MUTE);
                else if (c == SND_ORIGINAL && v == 100) assert(action == SND_PASS);
                else {
                    assert(action == SND_PLAY);
                    assert(p == &snd_set_of(c)->p[SND_WAVS[i].kind]);
                }
            }
        }
    }
}

int main(int argc, char **argv) {
    check_choices();
    assert(argc == 3);
    assert(buzzer_play(7, "warning.wav", true, 0) == 0);
    void *lib = dlopen(argv[1], RTLD_NOW | RTLD_LOCAL);
    assert(lib);
    assert(!dlsym(RTLD_DEFAULT, "_ZN13BuzzerManager11getInstanceEv"));
    check_stock();
    static const tg_host host = { .cfg_get = config, .log = logger };
    assert(tg_mod_init(&host) == 0);
    int mode = atoi(argv[2]);
    assert(g_active == (mode != 0));
    check_stock();
    if (mode == 2) {
        assert(buzzer_play(7, "4-Back.wav", false, 0) == 1);
        for (int i = 0; i < 1000 && __atomic_load_n(&g_active, __ATOMIC_ACQUIRE); i++) usleep(1000);
        assert(!__atomic_load_n(&g_active, __ATOMIC_ACQUIRE));
    }
    if (mode != 1) {
        assert(buzzer_play(7, "4-Back.wav", false, 0) == 47);
        check_stock();
        return 0;
    }
    int fds[2];
    assert(pipe(fds) == 0);
    int *sink = dlsym(lib, "note_fd");
    assert(sink);
    *sink = fds[1];
    const char *names[] = {"15-MoveFocus.wav", "2-ButtonAndSelectBox.wav", "4-Back.wav"};
    const snd_note *patterns[] = {wood_move, wood_select, wood_back};
    for (int k = 0; k < 3; k++) {
        assert(buzzer_play(7, names[k], false, 0) == 1);
        for (int j = 0; j < (k ? 4 : 3); j++) {
            int got[3];
            assert(read(fds[0], got, sizeof got) == sizeof got);
            const snd_note *n = &patterns[k][j];
            assert(got[0] == n->hz && got[1] == snd_duty(n->duty, 50) && got[2] == n->ms);
        }
        check_stock();
    }
    /* Hold the first note in the player while a second click queues and mute arrives. */
    int gate[2], first[3];
    assert(pipe(gate) == 0);
    int *pause_fd = dlsym(lib, "pause_fd");
    assert(pause_fd);
    __atomic_store_n(pause_fd, gate[0], __ATOMIC_RELEASE);
    assert(buzzer_play(7, names[1], false, 0) == 1);
    assert(read(fds[0], first, sizeof first) == sizeof first);
    assert(buzzer_play(7, names[2], false, 0) == 1);
    mute = 1;
    tg_mod_changed(TG_CHANGED_CONFIG);
    assert(g_choice == SND_OFF && !g_all);
    assert(buzzer_play(7, names[0], false, 0) == 1);
    check_stock();
    pthread_mutex_lock(&g_mu);
    assert(!g_pending && !g_pending_stock);
    pthread_mutex_unlock(&g_mu);
    int quick = getenv("QUICK_UNMUTE") != NULL;
    if (quick) {
        mute = 0;
        tg_mod_changed(TG_CHANGED_CONFIG);
    }
    assert(write(gate[1], "x", 1) == 1);
    if (quick) {
        /* Only the new preview should be heard, starting at its first note. */
        for (size_t j = 0; j < sizeof wood_select / sizeof *wood_select; j++) {
            int got[3];
            assert(read(fds[0], got, sizeof got) == sizeof got);
            assert(got[0] == wood_select[j].hz && got[1] == snd_duty(wood_select[j].duty, 50));
        }
    }
    struct pollfd reader = { .fd = fds[0], .events = POLLIN };
    assert(poll(&reader, 1, 100) == 0);
    check_stock();
    return 0;
}
