/*
 * auth.c, the write token: the compare every write goes through, and the
 * provisioning rules around it. Run against the real settings and NVS stack,
 * on native_sim's simulated flash.
 *
 * SPDX-License-Identifier: MIT
 */
#include <errno.h>
#include <string.h>

#include <zephyr/settings/settings.h>
#include <zephyr/ztest.h>

#include "auth.h"

#define TOK "abcdefghijklmnop0123456789ABCDEF"   /* 32, as the script makes */

static void *setup(void)
{
	zassert_ok(settings_subsys_init());
	return NULL;
}

static void before(void *f)
{
	ARG_UNUSED(f);
	(void)pmc_auth_clear();
}

ZTEST(auth, test_nothing_provisioned_refuses_everything)
{
	zassert_false(pmc_auth_configured());
	zassert_equal(pmc_auth_len(), 0);
	zassert_false(pmc_auth_ok(""));
	zassert_false(pmc_auth_ok(TOK));
	zassert_false(pmc_auth_ok(NULL));
}

ZTEST(auth, test_exact_token_only)
{
	zassert_ok(pmc_auth_set(TOK));
	zassert_true(pmc_auth_configured());
	zassert_equal(pmc_auth_len(), strlen(TOK));

	zassert_true(pmc_auth_ok(TOK));
	zassert_false(pmc_auth_ok(NULL));
	zassert_false(pmc_auth_ok(""));
	/* A prefix, the token with one more character, and one byte changed
	 * at each end: the length is part of the comparison, and so is every
	 * byte. */
	zassert_false(pmc_auth_ok("abcdefghijklmnop0123456789ABCDE"));
	zassert_false(pmc_auth_ok(TOK "x"));
	zassert_false(pmc_auth_ok("Xbcdefghijklmnop0123456789ABCDEF"));
	zassert_false(pmc_auth_ok("abcdefghijklmnop0123456789ABCDEX"));
	/* Case matters. */
	zassert_false(pmc_auth_ok("ABCDEFGHIJKLMNOP0123456789ABCDEF"));
}

ZTEST(auth, test_length_bounds)
{
	char s[PMC_AUTH_TOKEN_MAX + 2];

	memset(s, 'a', sizeof(s));

	s[PMC_AUTH_TOKEN_MIN - 1] = '\0';
	zassert_equal(pmc_auth_set(s), -EINVAL, "15 characters accepted");
	zassert_false(pmc_auth_configured(), "a refused set changed state");

	s[PMC_AUTH_TOKEN_MIN - 1] = 'a';
	s[PMC_AUTH_TOKEN_MIN] = '\0';
	zassert_ok(pmc_auth_set(s));
	zassert_true(pmc_auth_ok(s));

	memset(s, 'b', sizeof(s));
	s[PMC_AUTH_TOKEN_MAX] = '\0';
	zassert_ok(pmc_auth_set(s));
	zassert_true(pmc_auth_ok(s));

	s[PMC_AUTH_TOKEN_MAX] = 'b';
	s[PMC_AUTH_TOKEN_MAX + 1] = '\0';
	zassert_equal(pmc_auth_set(s), -EINVAL, "65 characters accepted");
	zassert_equal(pmc_auth_len(), PMC_AUTH_TOKEN_MAX,
		      "a refused set replaced the token it had");

	zassert_equal(pmc_auth_set(NULL), -EINVAL);
}

ZTEST(auth, test_only_form_safe_characters)
{
	/* The panel sends the token in a form field that is not
	 * percent-decoded, so anything a browser would escape can never match
	 * there. Each of these is 16+ characters, so only the character is
	 * wrong. */
	static const char *const bad[] = {
		"abcdefghijklmno+", "abcdefghijklmno%", "abcdefghijklmno&",
		"abcdefghijklmno=", "abcdefghijklmno/", "abcdefghijklmno.",
		"abcdefgh ijklmno", "abcdefghijklmn\xc3\xa9", "\"bcdefghijklmnop",
	};

	zassert_ok(pmc_auth_set(TOK));
	for (size_t i = 0; i < ARRAY_SIZE(bad); i++) {
		zassert_equal(pmc_auth_set(bad[i]), -EINVAL, "accepted '%s'",
			      bad[i]);
	}
	zassert_true(pmc_auth_ok(TOK), "a refused token replaced the stored one");

	/* Exactly the -Generate alphabet. */
	zassert_ok(pmc_auth_set("AZaz09-_AZaz09-_"));
	zassert_true(pmc_auth_ok("AZaz09-_AZaz09-_"));
	zassert_true(pmc_auth_token_chars_ok("A-z_9", 5));
	zassert_false(pmc_auth_token_chars_ok("A-z_9", 6), "the NUL is a char");
	zassert_false(pmc_auth_token_chars_ok(NULL, 0));
}

ZTEST(auth, test_replace_and_clear)
{
	zassert_ok(pmc_auth_set(TOK));
	zassert_ok(pmc_auth_set("zyxwvutsrqponmlkji"));
	zassert_false(pmc_auth_ok(TOK), "the old token still opens it");
	zassert_true(pmc_auth_ok("zyxwvutsrqponmlkji"));

	zassert_ok(pmc_auth_clear());
	zassert_false(pmc_auth_configured());
	zassert_false(pmc_auth_ok("zyxwvutsrqponmlkji"));
}

ZTEST(auth, test_survives_a_settings_reload)
{
	/* What a reboot does: persist.c loads the "pmc" subtree, and the
	 * stored record comes back through the handler. */
	zassert_ok(pmc_auth_set(TOK));
	zassert_ok(settings_load_subtree("pmc"));
	zassert_true(pmc_auth_ok(TOK));

	zassert_ok(pmc_auth_clear());
	zassert_ok(settings_load_subtree("pmc"));
	zassert_false(pmc_auth_configured(), "a cleared token came back");
}

ZTEST(auth, test_refusal_counter)
{
	const uint32_t n = pmc_auth_refusals();

	pmc_auth_note_refusal();
	pmc_auth_note_refusal();
	zassert_equal(pmc_auth_refusals(), n + 2);
}

ZTEST_SUITE(auth, NULL, setup, before, NULL, NULL);
