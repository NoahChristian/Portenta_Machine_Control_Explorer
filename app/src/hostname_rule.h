/*
 * Which names the board may answer to.
 *
 * SPDX-License-Identifier: MIT
 * Written by Noah Christian (C) 2026
 *
 * One DNS label, as RFC 1123 has it: 1 to 63 characters of letters, digits
 * and hyphens, neither starting nor ending with a hyphen. LOWERCASE ONLY,
 * though mDNS matches without regard to case, so the name a person types
 * and the name the board reports are the same string. No dots: the board
 * answers to <name>.local, and a dot would make that a different domain.
 */
#ifndef PMC_HOSTNAME_RULE_H
#define PMC_HOSTNAME_RULE_H

#include <stdbool.h>
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

#define PMC_HOSTNAME_MAX 63

bool pmc_hostname_valid(const char *s, size_t len);

#ifdef __cplusplus
}
#endif

#endif /* PMC_HOSTNAME_RULE_H */
