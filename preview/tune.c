// SPDX-License-Identifier: AGPL-3.0-or-later
#include "../rtttl.h"
char input[TUNE_BYTES];
tune_score score;
int parse(void) { return tune_parse(input, &score) ? score.count : 0; }
