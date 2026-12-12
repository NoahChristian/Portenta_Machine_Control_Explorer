/*
 * One field out of an application/x-www-form-urlencoded body.
 *
 * SPDX-License-Identifier: MIT
 * Written by Noah Christian (C) 2026
 *
 * Moved from io_post.cpp unchanged but for the name; see form_field.h.
 */
#include <string.h>

#include "form_field.h"

const char *pmc_form_field(const char *body, const char *key,
			   char *out, size_t cap)
{
	const size_t klen = strlen(key);
	const char *p = body;

	while (p != NULL && *p != '\0') {
		const char *amp;

		if (strncmp(p, key, klen) == 0 && p[klen] == '=') {
			size_t n;

			p += klen + 1;
			amp = strchr(p, '&');
			n = (amp != NULL) ? (size_t)(amp - p) : strlen(p);
			if (n >= cap) {
				return NULL;
			}
			memcpy(out, p, n);
			out[n] = '\0';
			return out;
		}
		amp = strchr(p, '&');
		p = (amp != NULL) ? amp + 1 : NULL;
	}
	return NULL;
}
