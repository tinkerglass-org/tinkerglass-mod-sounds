#include <assert.h>
#include "../sounds.c"

static int config(const char *mod, const char *key, char *out, int len) {
    (void)mod; (void)len;
    if (strcmp(key, "all")) return 0;
    strcpy(out, "0");
    return 1;
}

static void logger(char level, const char *component, const char *fmt, ...) {
    (void)level; (void)component; (void)fmt;
}

static void check_stock(void) {
    assert(buzzer_play(7, "warning.wav", true, 3) == 42);
    assert(gs_buzzer_playback(NULL, 440, 25, 80) == 43);
}

int main(int argc, char **argv) {
    assert(argc == 3);
    /* A child can call either hook before the buzzer library loads. */
    assert(gs_buzzer_playback(NULL, 440, 25, 80) == -1);
    assert(dlopen(argv[1], RTLD_NOW | RTLD_LOCAL));
    assert(!dlsym(RTLD_DEFAULT, "_ZN13BuzzerManager11getInstanceEv"));
    check_stock();
    static const tg_host host = { .cfg_get = config, .log = logger };
    assert(tg_mod_init(&host) == 0);
    assert(g_active == atoi(argv[2]));
    check_stock();
    return 0;
}
