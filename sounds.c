/*
 * sounds — choose how the goggles' buttons sound (patterns.h).
 *
 * The UI asks for a sound with buzzer_play(id, wav, sync, count) from
 * libapp_util.so. DJI's BuzzerManager maps the WAV name to a pattern of
 * buzzer.json and plays it note by note on its own thread, each note through
 * BuzzerManager::playBack(freq, duty, ms), which writes the PWM files the
 * stock code opened at start. This mod interposes buzzer_play: sounds a set
 * replaces are played by our thread through that same playBack (so nothing is
 * opened or written that the stock UI doesn't write anyway, and DJI's mute
 * flag and mutex still apply); everything else goes to the real buzzer_play.
 *
 * Volume scales the duty of the notes we play (patterns.h, snd_duty); away
 * from 100 % Original's clicks are played by us from DJI's own patterns.
 *
 * "Apply to all sounds": every note of DJI's player, ours included, ends in
 * gs_buzzer_playback(buzzer, freq, duty, ms) (libapp_util.so, called through
 * its PLT, so a preload can wrap it). With the setting on, the wrapper scales
 * the notes DJI plays by the volume, or with Off sleeps through them instead
 * of sounding, so DJI's timing, repeats and stop stay as they are. Notes from
 * our own thread are already scaled and pass untouched.
 *
 * The settings are live: the loader's change notice (tg_mod_changed) re-reads them and plays
 * the new choice or volume once as a preview, so no UI reload is needed.
 * SPDX-License-Identifier: AGPL-3.0-or-later
 */
#include <dlfcn.h>
#include <pthread.h>
#include <stdbool.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

#include "tg.h"
/* The N3 UI loads libraries locally. The G3 release SDK predates tg_sym.h. */
#ifdef TG_FLAT
#include "tg_sym.h"
#endif
#include "patterns.h"
#include "rtttl.h"

TG_MOD("sounds");

#define PREVIEW_WAV "2-ButtonAndSelectBox.wav"   /* what Original's preview asks DJI for */

typedef int (*buzzer_play_fn)(unsigned int, const char *, bool, unsigned int);
typedef void *(*get_instance_fn)(void);
typedef int (*play_back_fn)(void *, int, int, int);
typedef int (*gs_playback_fn)(void *, unsigned int, unsigned int, int);

static const tg_host *H;
static int g_active;                 /* tg_mod_init ran and DJI's buzzer API was found */
static int g_choice = SND_ORIGINAL;
static int g_volume = SND_VOL_DEFAULT;
static int g_all = 1;                /* volume and Off apply to every buzzer sound */
static buzzer_play_fn g_real_play;
#ifdef TG_FLAT
static int g_waiting;
static int g_cancel_current;         /* stays set across a quick unmute until the next dequeue */
static int g_stock_calls;            /* active forwarding calls to DJI's buzzer_play */
static int g_late_stock_seen;        /* first late-load call was stock audio */
#endif
#ifndef TG_FLAT
static gs_playback_fn g_real_note;   /* the real gs_buzzer_playback */
#endif
static pthread_t g_worker;           /* our thread: its notes are scaled already */
static get_instance_fn g_instance;   /* BuzzerManager::getInstance() */
static play_back_fn g_play_back;     /* BuzzerManager::playBack(int, int, int) */

/* one pending request; a newer one replaces it (fast scrolling drops clicks
 * instead of queueing them) */
static pthread_mutex_t g_mu = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t g_cv;
#ifdef TG_FLAT
#endif
static const snd_pattern *g_pending;
static int g_pending_stock;          /* preview of Original: one stock click */

enum tune_trigger { TUNE_OFF, TUNE_STARTUP, TUNE_SELECT };
static int g_trigger;
static tune_score g_score;
static int g_pending_tune, g_stop_tune;

static void load_tune(void) {
    char mode[16], text[TUNE_BYTES + 1];
    int trigger = TUNE_OFF;
    tune_score score = {0};
    if (H->cfg_get(NULL, "trigger", mode, sizeof mode) > 0) {
        if (!strcmp(mode, "Startup")) trigger = TUNE_STARTUP;
        if (!strcmp(mode, "Select")) trigger = TUNE_SELECT;
    }
    if (trigger && (H->cfg_get(NULL, "tune", text, sizeof text) <= 0 || !tune_parse(text, &score))) {
        TG_LOG(H, TG_WARN, "Invalid RTTTL tune, using regular navigation sounds");
        trigger = TUNE_OFF;
    }
    pthread_mutex_lock(&g_mu);
    if (trigger != g_trigger || score.count != g_score.count ||
        memcmp(score.notes, g_score.notes, sizeof score.notes)) {
        __atomic_store_n(&g_stop_tune, 1, __ATOMIC_RELEASE);
        g_pending_tune = 0;
        g_trigger = trigger;
        g_score = score;
    }
    pthread_mutex_unlock(&g_mu);
}

static int request_tune(int event) {
    pthread_mutex_lock(&g_mu);
    int enabled = g_trigger == event && __atomic_load_n(&g_choice, __ATOMIC_RELAXED) != SND_OFF;
    if (enabled) {
        __atomic_store_n(&g_stop_tune, 1, __ATOMIC_RELEASE);
        g_pending = NULL;
        g_pending_stock = 0;
        g_pending_tune = 1;
        pthread_cond_signal(&g_cv);
    }
    pthread_mutex_unlock(&g_mu);
    return enabled;
}

static void cancel_playback(void) {
    pthread_mutex_lock(&g_mu);
#ifdef TG_FLAT
    /* Stock audio takes priority over both remaining notes and queued previews. */
    __atomic_store_n(&g_cancel_current, 1, __ATOMIC_RELEASE);
    g_pending = NULL;
    g_pending_stock = 0;
#endif
    __atomic_store_n(&g_stop_tune, 1, __ATOMIC_RELEASE);
    g_pending_tune = 0;
    pthread_mutex_unlock(&g_mu);
}

static void request(const snd_pattern *p, int stock) {
    pthread_mutex_lock(&g_mu);
#ifdef TG_FLAT
    if (!p && !stock) __atomic_store_n(&g_cancel_current, 1, __ATOMIC_RELEASE);
    if (__atomic_load_n(&g_choice, __ATOMIC_RELAXED) == SND_OFF) {
        p = NULL;
        stock = 0;
    }
#endif
    __atomic_store_n(&g_stop_tune, 1, __ATOMIC_RELEASE);
    g_pending_tune = 0;
    g_pending = p;
    g_pending_stock = stock;
    pthread_cond_signal(&g_cv);
    pthread_mutex_unlock(&g_mu);
}

static int is_nav_sound(const char *wav, unsigned int count) {
    int kind = snd_kind_of(wav);
    if (kind < 0 || count) return 0;
#ifdef TG_FLAT
    if (kind == SND_DONE) return 0;
#endif
    return 1;
}

int buzzer_play(unsigned int id, const char *wav, bool sync, unsigned int count);

static buzzer_play_fn resolve_real_play(void) {
    buzzer_play_fn real = __atomic_load_n(&g_real_play, __ATOMIC_SEQ_CST);
    if (!real) {
#ifdef TG_FLAT
        real = (buzzer_play_fn)tg_sym_next("buzzer_play", (const void *)buzzer_play);
        if (real) __atomic_store_n(&g_real_play, real, __ATOMIC_SEQ_CST);
#else
        real = (buzzer_play_fn)dlsym(RTLD_NEXT, "buzzer_play");
        __atomic_store_n(&g_real_play, real, __ATOMIC_SEQ_CST);
#endif
    }
    return real;
}

/* Exported: preloaded into dji_glasses' children too, where tg_mod_init never
 * ran; resolve the real function lazily. */
__attribute__((visibility("default")))
int buzzer_play(unsigned int id, const char *wav, bool sync, unsigned int count) {
    int nav = is_nav_sound(wav, count);
    if (__atomic_load_n(&g_active, __ATOMIC_ACQUIRE)) {
        if (!count && snd_kind_of(wav) == SND_SELECT && request_tune(TUNE_SELECT)) return 1;
        const snd_pattern *p = NULL;
        switch (snd_decide(__atomic_load_n(&g_choice, __ATOMIC_RELAXED), __atomic_load_n(&g_volume, __ATOMIC_RELAXED),
                           wav, count, &p)) {
        case SND_MUTE: return 1;
        case SND_PLAY: request(p, 0); return 1;   /* async even if sync: the UI never waits for us */
        default: cancel_playback(); break;
        }
    }
#ifdef TG_FLAT
    if (!nav) {
        __atomic_store_n(&g_cancel_current, 1, __ATOMIC_SEQ_CST);
        __atomic_fetch_add(&g_stock_calls, 1, __ATOMIC_SEQ_CST);
        if (__atomic_load_n(&g_waiting, __ATOMIC_SEQ_CST))
            __atomic_store_n(&g_late_stock_seen, 1, __ATOMIC_SEQ_CST);
    }
    buzzer_play_fn real = __atomic_load_n(&g_real_play, __ATOMIC_SEQ_CST);
    if (!real) {
        real = (buzzer_play_fn)tg_sym_next("buzzer_play", (const void *)buzzer_play);
        if (real) {
            __atomic_store_n(&g_real_play, real, __ATOMIC_SEQ_CST);
            if (__atomic_load_n(&g_waiting, __ATOMIC_SEQ_CST)) {
                pthread_mutex_lock(&g_mu);
                pthread_cond_signal(&g_cv);
                pthread_mutex_unlock(&g_mu);
            }
        }
    }
    int ret = real ? real(id, wav, sync, count) : 0;
    if (!nav) __atomic_fetch_sub(&g_stock_calls, 1, __ATOMIC_SEQ_CST);
    return ret;
#else
    (void)nav;
    buzzer_play_fn real = resolve_real_play();
    return real ? real(id, wav, sync, count) : 0;
#endif
}

/* The N3 trial must never intercept individual notes of stock alerts. */
#ifndef TG_FLAT
/* Exported: every buzzer note, DJI's and ours, goes through here. */
__attribute__((visibility("default")))
int gs_buzzer_playback(void *buzzer, unsigned int hz, unsigned int duty, int ms) {
    if (__atomic_load_n(&g_active, __ATOMIC_ACQUIRE) && !pthread_equal(pthread_self(), g_worker)) {
        int d = snd_note_duty(__atomic_load_n(&g_choice, __ATOMIC_RELAXED), __atomic_load_n(&g_volume, __ATOMIC_RELAXED),
                              __atomic_load_n(&g_all, __ATOMIC_RELAXED), (int)duty);
        if (d < 0) {   /* silent, but as long as the note: DJI's timing stays */
            if (ms > 0) usleep((useconds_t)ms * 1000);
            return 0;
        }
        duty = (unsigned int)d;
    }
    gs_playback_fn real = __atomic_load_n(&g_real_note, __ATOMIC_RELAXED);
    if (!real) {
        real = (gs_playback_fn)dlsym(RTLD_NEXT, "gs_buzzer_playback");
        __atomic_store_n(&g_real_note, real, __ATOMIC_RELAXED);
    }
    return real ? real(buzzer, hz, duty, ms) : -1;
}
#endif

static void play(const snd_pattern *p, int custom) {
    void *mgr = g_instance();
    if (!mgr) {
#ifdef TG_FLAT
        __atomic_store_n(&g_active, 0, __ATOMIC_RELEASE);
        TG_LOG(H, TG_WARN, "buzzer manager unavailable; subsequent clicks stay stock");
#endif
        return;
    }
    int vol = __atomic_load_n(&g_volume, __ATOMIC_RELAXED);
    for (int i = 0; i < p->count; i++) {
#ifdef TG_FLAT
        /* A note already in the player must finish on its own. */
        if (__atomic_load_n(&g_cancel_current, __ATOMIC_SEQ_CST) ||
            __atomic_load_n(&g_stock_calls, __ATOMIC_SEQ_CST)) return;
#endif
        if (custom && __atomic_load_n(&g_stop_tune, __ATOMIC_ACQUIRE)) return;
        const snd_note *n = &p->n[i];
        if (n->duty) g_play_back(mgr, n->hz, snd_duty(n->duty, vol), n->ms);   /* blocks for the note */
        else usleep((useconds_t)n->ms * 1000);
    }
}

static int read_choice(void) {
    char v[32];
    return snd_choice(H->cfg_get(NULL, "sound", v, sizeof v) > 0 ? v : SND_CHOICE_DEFAULT);   /* unset: the default; unknown: Original */
}

static int read_volume(void) {
    char v[16];
    if (H->cfg_get(NULL, "volume", v, sizeof v) <= 0) return SND_VOL_DEFAULT;
    int x = atoi(v);
    return x < SND_VOL_MIN ? SND_VOL_MIN : x > SND_VOL_MAX ? SND_VOL_MAX : x;
}

static int read_all(void) {
#ifdef TG_FLAT
    return 0;
#else
    char v[8];
    return H->cfg_get(NULL, "all", v, sizeof v) <= 0 || strcmp(v, "0") != 0;   /* unset: on */
#endif
}

/* Play the current choice once at the current volume (after a change). */
static void preview(void) {
    int c = __atomic_load_n(&g_choice, __ATOMIC_RELAXED);
    if (c == SND_OFF) {
#ifdef TG_FLAT
        request(NULL, 0);
#endif
        return;
    }
    if (c == SND_ORIGINAL && __atomic_load_n(&g_volume, __ATOMIC_RELAXED) == 100) request(NULL, 1);   /* DJI's own */
    else request(&snd_set_of(c)->p[SND_SELECT], 0);
}

#ifdef TG_FLAT
static int resolve_player(void) {
    /* C++ members of DJI's BuzzerManager (libapp_util.so), by their mangled names */
    g_instance = (get_instance_fn)tg_sym("_ZN13BuzzerManager11getInstanceEv");
    g_play_back = (play_back_fn)tg_sym("_ZN13BuzzerManager8playBackEiii");
    return g_instance && g_play_back;
}

static void activate(void) {
    __atomic_store_n(&g_active, 1, __ATOMIC_RELEASE);
    TG_LOG(H, TG_INFO, "sound set: %s, volume %d %%, all sounds %s",
           snd_choice_name(__atomic_load_n(&g_choice, __ATOMIC_RELAXED)),
           __atomic_load_n(&g_volume, __ATOMIC_RELAXED),
           __atomic_load_n(&g_all, __ATOMIC_RELAXED) ? "on" : "off");
}

#endif

static void *worker(void *arg) {
    (void)arg;
#ifdef TG_FLAT
    if (__atomic_load_n(&g_waiting, __ATOMIC_SEQ_CST)) {
        pthread_mutex_lock(&g_mu);
        while (!__atomic_load_n(&g_real_play, __ATOMIC_SEQ_CST)) pthread_cond_wait(&g_cv, &g_mu);
        pthread_mutex_unlock(&g_mu);
        __atomic_store_n(&g_waiting, 0, __ATOMIC_RELEASE);
        if (!resolve_player()) {
            TG_LOG(H, TG_WARN, "DJI's buzzer API not found; all sounds stay stock");
            return NULL;
        }
        g_choice = read_choice();
        g_volume = read_volume();
        load_tune();
        activate();
        if (!__atomic_load_n(&g_late_stock_seen, __ATOMIC_SEQ_CST))
            request_tune(TUNE_STARTUP);
    }
#endif
    for (;;) {
        pthread_mutex_lock(&g_mu);
        while (!g_pending && !g_pending_stock && !g_pending_tune) pthread_cond_wait(&g_cv, &g_mu);
        const snd_pattern *p = g_pending;
        int stock = g_pending_stock;
        int custom = g_pending_tune;
        tune_score score;
        if (custom) {
            score = g_score;
            g_pending_tune = 0;
            __atomic_store_n(&g_stop_tune, 0, __ATOMIC_RELEASE);
        }
        g_pending = NULL;
        g_pending_stock = 0;
#ifdef TG_FLAT
        __atomic_store_n(&g_cancel_current, 0, __ATOMIC_RELAXED);
#endif
        pthread_mutex_unlock(&g_mu);

        if (custom) {
            snd_note notes[TUNE_NOTES];
            for (int i = 0; i < score.count; i++) {
                tune_note n = score.notes[i];
                notes[i] = (snd_note){n.hz, n.hz ? 8 : 0, n.ms};
            }
            play(&(snd_pattern){notes, score.count}, 1);
        } else if (p) play(p, 0);
#ifdef TG_FLAT
        /* A failed manager disables custom playback, including work queued during lookup. */
        if (!__atomic_load_n(&g_active, __ATOMIC_ACQUIRE)) return NULL;
#endif
        if (stock) {
#ifdef TG_FLAT
            if (__atomic_load_n(&g_cancel_current, __ATOMIC_SEQ_CST) ||
                __atomic_load_n(&g_stock_calls, __ATOMIC_SEQ_CST)) continue;
#endif
            /* Bypass our interposer so a Select tune never replaces the stock preview. */
            buzzer_play_fn real = resolve_real_play();
            if (real) real(0, PREVIEW_WAV, false, 0);
        }
    }
    return NULL;
}

/* The loader's notice: new settings. A new choice or volume plays once as a preview. */
__attribute__((visibility("default"))) void tg_mod_changed(int what) {
    if (!(what & TG_CHANGED_CONFIG) || !__atomic_load_n(&g_active, __ATOMIC_ACQUIRE)) return;
    load_tune();
    int c = read_choice(), v = read_volume(), all = read_all();
    if (all != __atomic_load_n(&g_all, __ATOMIC_RELAXED)) {
        __atomic_store_n(&g_all, all, __ATOMIC_RELAXED);
        TG_LOG(H, TG_INFO, "all sounds: %s", all ? "on" : "off");
    }
    if (c == __atomic_load_n(&g_choice, __ATOMIC_RELAXED) && v == __atomic_load_n(&g_volume, __ATOMIC_RELAXED)) return;
    __atomic_store_n(&g_choice, c, __ATOMIC_RELAXED);
    __atomic_store_n(&g_volume, v, __ATOMIC_RELAXED);
    if (c == SND_OFF) cancel_playback();
    TG_LOG(H, TG_INFO, "sound set: %s, volume %d %%", snd_choice_name(c), v);
    preview();
}

__attribute__((visibility("default")))
int tg_mod_init(const tg_host *host) {
    H = host;
    g_choice = read_choice();
    g_volume = read_volume();
    g_all = read_all();
    load_tune();

#ifdef TG_FLAT
    /* Wait for the stock forwarding path before handling any navigation requests. */
    int late = !tg_sym_next("buzzer_play", (const void *)buzzer_play);
    if (!late && !resolve_player()) {
#else
    /* C++ members of DJI's BuzzerManager (libapp_util.so), by their mangled names */
    g_instance = (get_instance_fn)dlsym(RTLD_DEFAULT, "_ZN13BuzzerManager11getInstanceEv");
    g_play_back = (play_back_fn)dlsym(RTLD_DEFAULT, "_ZN13BuzzerManager8playBackEiii");
    if (!g_instance || !g_play_back) {
#endif
        TG_LOG(H, TG_WARN, "DJI's buzzer API not found; all sounds stay stock");
        return 0;
    }

    pthread_condattr_t ca;
    pthread_condattr_init(&ca);
    pthread_condattr_setclock(&ca, CLOCK_MONOTONIC);
    pthread_cond_init(&g_cv, &ca);
    pthread_condattr_destroy(&ca);
    pthread_attr_t a;
    pthread_attr_init(&a);
    pthread_attr_setdetachstate(&a, PTHREAD_CREATE_DETACHED);
#ifdef TG_FLAT
    __atomic_store_n(&g_waiting, late, __ATOMIC_SEQ_CST);
#endif
    int r = pthread_create(&g_worker, &a, worker, NULL);
    pthread_attr_destroy(&a);
    if (r != 0) {
#ifdef TG_FLAT
        __atomic_store_n(&g_waiting, 0, __ATOMIC_RELEASE);
#endif
        TG_LOG(H, TG_ERROR, "no sound thread; all sounds stay stock");
        return 0;
    }

#ifdef TG_FLAT
    if (late) return 0;
    activate();
#else
    __atomic_store_n(&g_active, 1, __ATOMIC_RELEASE);
    TG_LOG(H, TG_INFO, "sound set: %s, volume %d %%, all sounds %s", snd_choice_name(g_choice), g_volume,
           g_all ? "on" : "off");
#endif
    request_tune(TUNE_STARTUP);
    return 0;
}
