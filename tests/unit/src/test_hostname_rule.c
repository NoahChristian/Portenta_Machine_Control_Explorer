/*
 * pmc_hostname_valid(): the names `mdnsname set` will store.
 *
 * SPDX-License-Identifier: MIT
 */
#include <string.h>

#include <zephyr/ztest.h>

#include "hostname_rule.h"

static bool v(const char *s)
{
	return pmc_hostname_valid(s, strlen(s));
}

ZTEST(hostname_rule, test_accepts)
{
	zassert_true(v("portentaexplorer"));
	zassert_true(v("pmc-line2"));
	zassert_true(v("a"));
	zassert_true(v("0"));
	zassert_true(v("a-b-c"));
}

ZTEST(hostname_rule, test_refuses)
{
	zassert_false(v(""));
	zassert_false(v("-lead"));
	zassert_false(v("trail-"));
	zassert_false(v("-"));
	zassert_false(v("Upper"), "mDNS names here are lowercase");
	zassert_false(v("under_score"));
	zassert_false(v("has.dot"), "one label; .local is added, not typed");
	zassert_false(v("has space"));
	zassert_false(v("caf\xc3\xa9"));
}

ZTEST(hostname_rule, test_length)
{
	char s[PMC_HOSTNAME_MAX + 2];

	memset(s, 'a', sizeof(s));
	zassert_true(pmc_hostname_valid(s, PMC_HOSTNAME_MAX));
	zassert_false(pmc_hostname_valid(s, PMC_HOSTNAME_MAX + 1));
}

ZTEST(hostname_rule, test_length_is_the_bound_not_a_nul)
{
	/* The settings record is not NUL-terminated, so the rule reads exactly
	 * `len` bytes. A NUL inside them is a refused character. */
	zassert_false(pmc_hostname_valid("ab\0cd", 5));
	zassert_true(pmc_hostname_valid("abcd-garbage", 4));
}

ZTEST_SUITE(hostname_rule, NULL, NULL, NULL, NULL, NULL);
