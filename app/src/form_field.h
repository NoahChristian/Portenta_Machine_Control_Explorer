/*
 * One field out of an application/x-www-form-urlencoded body.
 *
 * SPDX-License-Identifier: MIT
 * Written by Noah Christian (C) 2026
 *
 * Moved out of io_post.cpp (2026-12-12) so tests/unit can run it on
 * native_sim. Plain C with no Zephyr dependency.
 *
 * Nothing is percent-decoded: every value the /io route accepts is
 * [A-Za-z0-9_-] by construction - a channel name, a verb, a token, a
 * number - so anything carrying an escape fails to match the allow-list,
 * which is the outcome wanted anyway. Decoding would add a parser whose bugs
 * all point at a 24 V output.
 */
#ifndef PMC_FORM_FIELD_H
#define PMC_FORM_FIELD_H

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

/*
 * Copy the value of the first `key=` field in `body` into `out` and return
 * `out`. NULL when the key is absent, or when its value does not fit in `cap`
 * bytes with its terminator: a value is never truncated, so a too-long token
 * cannot match a shorter one by its prefix.
 *
 * A key matches only at the start of a field, so `v` does not match `val=`
 * and `token` does not match `xtoken=`.
 */
const char *pmc_form_field(const char *body, const char *key,
			   char *out, size_t cap);

#ifdef __cplusplus
}
#endif

#endif /* PMC_FORM_FIELD_H */
