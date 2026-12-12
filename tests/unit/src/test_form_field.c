/*
 * pmc_form_field(): how /io reads the token, the verb and its arguments.
 *
 * SPDX-License-Identifier: MIT
 */
#include <zephyr/ztest.h>

#include "form_field.h"

static char out[16];

static const char *f(const char *body, const char *key, size_t cap)
{
	memset(out, 'X', sizeof(out));
	return pmc_form_field(body, key, out, cap);
}

ZTEST(form_field, test_position)
{
	const char *b = "token=abc&do=set&chan=DO0";

	zassert_str_equal(f(b, "token", sizeof(out)), "abc");
	zassert_str_equal(f(b, "do", sizeof(out)), "set");
	zassert_str_equal(f(b, "chan", sizeof(out)), "DO0");
}

ZTEST(form_field, test_absent)
{
	zassert_is_null(f("token=abc&do=set", "v", sizeof(out)));
	zassert_is_null(f("", "token", sizeof(out)));
	/* A bare key with no '=' is not a field with an empty value. */
	zassert_is_null(f("token&do=set", "token", sizeof(out)));
	zassert_str_equal(f("token&do=set", "do", sizeof(out)), "set");
}

ZTEST(form_field, test_key_matches_only_whole_and_at_field_start)
{
	/* `v` must not take the value of `val`, nor `token` that of `xtoken`.
	 * Either would let one field stand in for another. */
	zassert_str_equal(f("val=3&v=1", "v", sizeof(out)), "1");
	zassert_str_equal(f("xtoken=evil&token=good", "token", sizeof(out)),
			  "good");
	zassert_is_null(f("xtoken=evil", "token", sizeof(out)));
	/* A key's text inside a value is not a key. */
	zassert_is_null(f("do=token=x", "token", sizeof(out)));
}

ZTEST(form_field, test_first_of_duplicates_wins)
{
	zassert_str_equal(f("v=1&v=0", "v", sizeof(out)), "1");
}

ZTEST(form_field, test_empty_and_embedded_equals)
{
	zassert_str_equal(f("do=&v=1", "do", sizeof(out)), "");
	zassert_str_equal(f("token=a=b", "token", sizeof(out)), "a=b");
}

ZTEST(form_field, test_never_truncates)
{
	/* cap 4 holds three characters and the terminator. A value that does
	 * not fit is refused outright, so a long token cannot be cut down to
	 * a prefix that happens to match. */
	zassert_str_equal(f("t=abc", "t", 4), "abc");
	zassert_is_null(f("t=abcd", "t", 4));
	zassert_is_null(f("t=abcd&u=1", "t", 4));
	zassert_str_equal(f("t=abcd&u=1", "u", 4), "1");
}

ZTEST_SUITE(form_field, NULL, NULL, NULL, NULL, NULL);
