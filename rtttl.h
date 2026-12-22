// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once

#define TUNE_BYTES 96
#define TUNE_NOTES 32
#define TUNE_MS 4000

typedef struct {
    unsigned short hz, ms;
} tune_note;

typedef struct {
    int count;
    tune_note notes[TUNE_NOTES];
} tune_score;

static inline int tune_lower(int c) {
    return c >= 'A' && c <= 'Z' ? c + 32 : c;
}

static inline int tune_number(const char **s, int fallback) {
    const char *p = *s;
    int x = 0;
    while (*p >= '0' && *p <= '9') {
        if (x > 999) return -1;
        x = x * 10 + *p++ - '0';
    }
    if (p == *s) return fallback;
    *s = p;
    return x;
}

static inline int tune_duration(int d) {
    return d >= 1 && d <= 64 && !(d & (d - 1));
}

/* Transpose the whole phrase together when it fits. Fold wider intervals
 * by octaves only where the piezo cannot reproduce the requested pitch. */
static inline int tune_parse(const char *text, tune_score *out) {
    char buf[TUNE_BYTES];
    int n = 0;
    for (int i = 0; text[i]; i++) {
        if (i >= TUNE_BYTES - 1 || text[i] < 32 || text[i] > 126) return 0;
        if (text[i] != ' ') buf[n++] = (char)tune_lower(text[i]);
    }
    buf[n] = 0;
    const char *s = buf;
    while (*s && *s != ':') s++;
    if (!*s) return 0;
    s++;
    int duration = 4, octave = 6, bpm = 63, seen = 0;
    while (*s != ':') {
        int key = *s++;
        int flag = key == 'd' ? 1 : key == 'o' ? 2 : key == 'b' ? 4 : 0;
        if (!flag || (seen & flag) || *s++ != '=') return 0;
        seen |= flag;
        int value = tune_number(&s, -1);
        if (flag == 1) duration = value;
        if (flag == 2) octave = value;
        if (flag == 4) bpm = value;
        if (*s == ':') break;
        if (*s++ != ',' || *s == ':') return 0;
    }
    if (!tune_duration(duration) || octave < 3 || octave > 8 || bpm < 25 || bpm > 900) return 0;
    s++;
    int total = 0, low = 120, high = 0;
    out->count = 0;
    do {
        if (out->count >= TUNE_NOTES) return 0;
        int d = tune_number(&s, duration);
        if (!tune_duration(d)) return 0;
        int key = *s++;
        static const int pitches[] = {9, 11, 0, 2, 4, 5, 7};
        if (key != 'p' && (key < 'a' || key > 'g')) return 0;
        int pitch = key == 'p' ? 0 : pitches[key - 'a'];
        if (*s == '#') {
            if (key == 'p') return 0;
            pitch++;
            s++;
        }
        int dot = *s == '.';
        if (dot) s++;
        int oct = tune_number(&s, octave);
        if (oct < 3 || oct > 8) return 0;
        if (!dot && *s == '.') { dot = 1; s++; }
        int divisor = bpm * d;
        int ms = ((dot ? 360000 : 240000) + divisor / 2) / divisor;
        if (ms < 8 || ms > 1000 || total + ms > TUNE_MS) return 0;
        total += ms;
        int semitone = key == 'p' ? 0 : oct * 12 + pitch;
        if (semitone && semitone < low) low = semitone;
        if (semitone > high) high = semitone;
        out->notes[out->count++] = (tune_note){semitone, ms};
        if (!*s) break;
        if (*s++ != ',') return 0;
    } while (1);
    if (!high) return 0;
    static const int base[] = {2093,2217,2349,2489,2637,2794,2960,3136,3322,3520,3729,3951};
    int shift = 0;
    while (low + shift < 79) shift += 12;
    while (high + shift > 99 && low + shift >= 91) shift -= 12;
    for (int i = 0; i < out->count; i++) {
        if (!out->notes[i].hz) continue;
        int k = out->notes[i].hz + shift;
        while (k > 99) k -= 12;
        int hz = base[k % 12];
        out->notes[i].hz = k < 84 ? (hz + 1) / 2 : k >= 96 ? hz * 2 : hz;
    }
    return 1;
}
