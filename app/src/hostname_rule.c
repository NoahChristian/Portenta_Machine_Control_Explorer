/*
 * Which names the board may answer to.
 *
 * SPDX-License-Identifier: MIT
 * Written by Noah Christian (C) 2026
 *
 * Plain C with no Zephyr dependency, so the unit tests compile it as it is.
 */
#include "hostname_rule.h"

bool pmc_hostname_valid(const char *s, size_t len)
{
	if (s == NULL || len == 0U || len > PMC_HOSTNAME_MAX) {
		return false;
	}
	if (s[0] == '-' || s[len - 1U] == '-') {
		return false;
	}
	for (size_t i = 0; i < len; i++) {
		char c = s[i];

		if (!((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') ||
		      c == '-')) {
			return false;
		}
	}
	return true;
}
