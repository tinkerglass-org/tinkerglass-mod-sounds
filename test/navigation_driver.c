// SPDX-License-Identifier: AGPL-3.0-or-later
#include <assert.h>
#include <poll.h>
#include <dlfcn.h>
#include <stdlib.h>
#include <unistd.h>
#include "tg.h"
#include "../patterns.h"
#include "../rtttl.h"
#include <stdbool.h>
#ifdef TG_FLAT
#include "ui_internal.h"
#include "uisound.h"
#include "tgc.h"
#else
typedef int (*ui_sound_player)(unsigned int, const char *, bool, unsigned int);
#endif

static ui_sound_player buzzer_play;
#ifdef TG_FLAT
static void queue_click(void) {
    assert(buzzer_play(7, "4-Back.wav", false, 0) == 1);
}
#endif
static int warned, ready;
static int mute;
static const char *trigger, *melody;
static const char *choice_name;
static const char *volume_str;
static int config(const char *mod, const char *key, char *out, int len) {
    (void)mod; (void)len;
#ifndef TG_FLAT
    if (!strcmp(key, "all")) { strcpy(out, "0"); return 1; }
#endif
    if (choice_name && !strcmp(key, "sound")) { strcpy(out, choice_name); return strlen(out); }
    if (volume_str && !strcmp(key, "volume")) { strcpy(out, volume_str); return strlen(out); }
    if (trigger && !strcmp(key, "trigger")) { strcpy(out, trigger); return strlen(out); }
    if (melody && !strcmp(key, "tune")) { strcpy(out, melody); return strlen(out); }
    if (!mute) return 0;
    if (!strcmp(key, "sound")) { strcpy(out, "Off"); return 3; }
    if (strcmp(key, "all")) return 0;
    strcpy(out, "1");
    return 1;
}

static void logger(char level, const char *component, const char *fmt, ...) {
    (void)component; (void)fmt;
    if (level == TG_INFO && strstr(fmt, "sound set:")) __atomic_store_n(&ready, 1, __ATOMIC_RELEASE);
    if (level == TG_WARN) __atomic_store_n(&warned, 1, __ATOMIC_RELEASE);
}

static void check_stock(void) {
#ifdef TG_FLAT
    assert(buzzer_play(7, "13-Connected.wav", true, 0) == 44);
#endif
    assert(buzzer_play(7, "warning.wav", true, 0) == 45);
    assert(buzzer_play(7, "warning.wav", true, 3) == 42);
    assert(buzzer_play(7, "4-Back.wav", true, 3) == 46);
}

#ifdef TG_FLAT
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

static void check_console(int notes) {
    char path[TGC_PATH_MAX];
    const char *root = getenv("TG_ROOT");
    assert(root && *root);
    tgc_join(path, sizeof path, TG_PATH_RUN, TG_FILE_UI_SOUND_SOCKET);
    assert(!strncmp(path, root, strlen(root)) && path[strlen(root)] == '/');
    char *slash = strrchr(path, '/');
    assert(slash);
    *slash = 0;
    assert(tgc_mkdirs(path, 0700) == 0);
    *slash = '/';
    int fd = ui_sound_open(path);
    assert(fd >= 0);
    tg_ui ui = { .sound_fd = -1 };
    tg_ui_key_sounds(&ui);
    /* The console sends Select for every key, including moves and Back. */
    for (int key = TG_UI_UP; key <= TG_UI_BACK; key++) {
        tg_ui_key_sound(&ui, key);
        assert(!ui.sound_warned);
        assert(ui_sound_poll(fd, buzzer_play) == 0);
        for (size_t j = 0; j < sizeof wood_select / sizeof *wood_select; j++) {
            int got[3];
            assert(read(notes, got, sizeof got) == sizeof got);
            assert(got[0] == wood_select[j].hz && got[1] == snd_duty(wood_select[j].duty, 50));
            assert(got[2] == wood_select[j].ms);
        }
    }
    close(ui.sound_fd);
    close(fd);
    assert(unlink(path) == 0);
}

#endif

static void expect_tone(int fd, int hz, int ms) {
    int note[3];
    assert(read(fd, note, sizeof note) == sizeof note);
    assert(note[0] == hz && note[1] == snd_duty(8, 50) && note[2] == ms);
}

static void check_tune(void *lib, const tg_host *host, int (*init)(const tg_host *), void (*changed)(int)) {
    tune_score score;
    assert(tune_parse("Ex:o=5,b=120,d=8: c#.,16p,16g5.", &score));
    assert(score.count == 3 && score.notes[0].hz == 2217 && score.notes[0].ms == 375);
    assert(score.notes[1].hz == 0 && score.notes[1].ms == 125 && score.notes[2].ms == 188);
    const char *bad[] = {"", "x::", "x::p", "x::c,", "x:d=3:c", "x:b=0:c", "x:o=99:c",
        "x::c#x", "x::c,,d", "x:b=60:c,c,c,c,c", "x:b=999999999:c", "x::c\nd"};
    for (size_t i = 0; i < sizeof bad / sizeof *bad; i++) assert(!tune_parse(bad[i], &score));
    int fds[2];
    assert(pipe(fds) == 0);
    int *sink = dlsym(lib, "note_fd");
    assert(sink);
    *sink = fds[1];
    trigger = "Startup";
    melody = "Tune:d=8,o=5,b=140:c,e,g";
    assert(init(host) == 0);
    expect_tone(fds[0], 2093, 214);
    expect_tone(fds[0], 2637, 214);
    expect_tone(fds[0], 3136, 214);
    changed(TG_CHANGED_CONFIG);
    struct pollfd reader = { .fd = fds[0], .events = POLLIN };
    assert(poll(&reader, 1, 50) == 0);
    trigger = "Select";
    melody = "Click:d=16,o=5,b=150:d";
    changed(TG_CHANGED_CONFIG);
    assert(buzzer_play(7, "2-ButtonAndSelectBox.wav", false, 0) == 1);
    expect_tone(fds[0], 2349, 100);
    check_stock();
    int gate[2];
    assert(pipe(gate) == 0);
    int *pause_fd = dlsym(lib, "pause_fd");
    assert(pause_fd);
    __atomic_store_n(pause_fd, gate[0], __ATOMIC_RELEASE);
    melody = "Pair:d=16,o=5,b=150:c,e";
    changed(TG_CHANGED_CONFIG);
    assert(buzzer_play(7, "6-EnterMenu.wav", false, 0) == 1);
    expect_tone(fds[0], 2093, 100);
    assert(buzzer_play(7, "warning.wav", true, 0) == 45);
    assert(write(gate[1], "x", 1) == 1);
    assert(poll(&reader, 1, 50) == 0);
    /* Original at 100% preview must bypass the Select tune interposer and call DJI directly. */
    int *pcalls = dlsym(lib, "preview_calls");
    assert(pcalls);
    __atomic_store_n(pcalls, 0, __ATOMIC_SEQ_CST);
    choice_name = "Original";
    volume_str = "100";
    trigger = "Select";
    melody = "Click:d=16,o=5,b=150:d";
    changed(TG_CHANGED_CONFIG);
    for (int i = 0; i < 1000 && !__atomic_load_n(pcalls, __ATOMIC_SEQ_CST); i++) usleep(1000);
    assert(__atomic_load_n(pcalls, __ATOMIC_SEQ_CST) == 1);
    assert(poll(&reader, 1, 50) == 0);
    choice_name = NULL;
    volume_str = NULL;
    mute = 1;
    changed(TG_CHANGED_CONFIG);
    assert(buzzer_play(7, "6-EnterMenu.wav", false, 0) == 1);
    assert(poll(&reader, 1, 50) == 0);
    melody = "broken";
    changed(TG_CHANGED_CONFIG);
    assert(__atomic_load_n(&warned, __ATOMIC_ACQUIRE));
}

int main(int argc, char **argv) {
    assert(argc == 4 || argc == 5);
    int mode = atoi(argv[3]);
    void *mod = dlopen(argv[1], RTLD_NOW | RTLD_GLOBAL);
    assert(mod);
    buzzer_play = (ui_sound_player)dlsym(mod, "buzzer_play");
    int (*init)(const tg_host *) = dlsym(mod, "tg_mod_init");
    void (*changed)(int) = dlsym(mod, "tg_mod_changed");
    assert(buzzer_play && init && changed);
    static const tg_host host = { .cfg_get = config, .log = logger };
    int late = argc == 5 && !strcmp(argv[4], "late");
    assert(buzzer_play(7, "warning.wav", true, 0) == 0);
    if (late) assert(init(&host) == 0);
#ifdef TG_FLAT
    check_choices();
    assert(!dlsym(mod, "gs_buzzer_playback"));
    void *lib = dlopen(argv[2], RTLD_NOW | RTLD_LOCAL);
    assert(lib && !dlsym(RTLD_DEFAULT, "_ZN13BuzzerManager11getInstanceEv"));
#else
    int (*note)(void *, unsigned, unsigned, int) = dlsym(mod, "gs_buzzer_playback");
    assert(note && note(NULL, 440, 25, 80) == -1);
    void *lib = dlopen(argv[2], RTLD_NOW | RTLD_GLOBAL);
    assert(lib);
#endif
    check_stock();
    if (argc == 5 && !strcmp(argv[4], "tune")) {
        check_tune(lib, &host, init, changed);
        return 0;
    }
    if (!late) assert(init(&host) == 0);
    if (late) {
        int *result = mode == 0 ? &warned : &ready;
        for (int i = 0; i < 1000 && !__atomic_load_n(result, __ATOMIC_ACQUIRE); i++) usleep(1000);
        assert(__atomic_load_n(result, __ATOMIC_ACQUIRE));
    }
    check_stock();
    assert(__atomic_load_n(&warned, __ATOMIC_ACQUIRE) == (mode == 0));
#ifndef TG_FLAT
    assert(note(NULL, 440, 25, 80) == 43);
#else
    if (mode == 2) {
        void (**queue)(void) = dlsym(lib, "queue_click");
        int *attempts = dlsym(lib, "attempts");
        assert(queue && attempts);
        *queue = queue_click;
        assert(buzzer_play(7, "4-Back.wav", false, 0) == 1);
        for (int i = 0; i < 1000 && !__atomic_load_n(&warned, __ATOMIC_ACQUIRE); i++) usleep(1000);
        assert(__atomic_load_n(&warned, __ATOMIC_ACQUIRE));
        usleep(50000);
        assert(__atomic_load_n(attempts, __ATOMIC_RELAXED) == 1);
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
    check_console(fds[0]);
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
    if (argc == 5 && !strcmp(argv[4], "warning")) {
        assert(buzzer_play(7, "warning.wav", true, 0) == 45);
        assert(write(gate[1], "x", 1) == 1);
        struct pollfd reader = { .fd = fds[0], .events = POLLIN };
        assert(poll(&reader, 1, 100) == 0);
        assert(buzzer_play(7, names[0], false, 0) == 1);
        assert(read(fds[0], first, sizeof first) == sizeof first);
        assert(first[0] == wood_move[0].hz);
        return 0;
    }
    mute = 1;
    changed(TG_CHANGED_CONFIG);
    assert(buzzer_play(7, names[0], false, 0) == 1);
    check_stock();
    int quick = argc == 5 && !strcmp(argv[4], "quick");
    if (quick) {
        mute = 0;
        changed(TG_CHANGED_CONFIG);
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
#endif
    return 0;
}
