/*
 * The name the board answers to over mDNS, provisioned per board.
 *
 * SPDX-License-Identifier: MIT
 * Written by Noah Christian (C) 2026
 *
 * WHY IT IS PROVISIONED. CONFIG_NET_HOSTNAME is compiled in, so every board
 * running this image answered to portentaexplorer.local, and two on one LAN
 * (local area network) fought over the name. The compiled value is still the
 * default; a name stored in NVS (non-volatile storage) replaces it, survives
 * every OTA (over-the-air update) because the kvs partition is outside both
 * image slots, and is set the same way the WiFi credentials and the write
 * token are: once, over the USB shell, by tools/hostname_provision.ps1.
 *
 * APPLIED LIVE. Zephyr's mDNS responder reads net_hostname_get() on every
 * query, so `mdnsname set` takes effect on the next query, without a reboot.
 *
 * DISCOVERY DOES NOT DEPEND ON IT. The host tools find this board over serial
 * by asking `mdnsname` and matching the "project" line, which is fixed, so a
 * renamed board is still found and still told apart from other Zephyr boards.
 */
#include <errno.h>
#include <string.h>

#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>
#include <zephyr/net/hostname.h>
#include <zephyr/settings/settings.h>
#include <zephyr/shell/shell.h>

#include "hostname_rule.h"

LOG_MODULE_REGISTER(pmc_host, LOG_LEVEL_INF);

BUILD_ASSERT(CONFIG_NET_HOSTNAME_MAX_LEN >= PMC_HOSTNAME_MAX,
	     "the stack must hold the longest name the rule accepts");

/* What the host tools match. Fixed, and deliberately not the hostname. */
#define PMC_PROJECT_ID "portentaexplorer"

#define PMC_HOST_KEY "pmc/host"

static bool s_provisioned;

static int apply(const char *name, size_t len)
{
	int rc = net_hostname_set(name, len);

	if (rc != 0) {
		LOG_ERR("net_hostname_set failed (%d)", rc);
	}
	return rc;
}

static int host_set(const char *key, size_t len, settings_read_cb read_cb,
		    void *cb_arg)
{
	char tmp[PMC_HOSTNAME_MAX];
	ssize_t n;

	if (settings_name_next(key, NULL) != 0) {
		return -ENOENT;
	}
	/* A stored name the rule refuses is ignored, not trimmed: the board
	 * then answers to the compiled default, which a person can find.
	 */
	if (len == 0U || len > sizeof(tmp)) {
		LOG_WRN("stored hostname is %u bytes - ignored", (unsigned)len);
		return 0;
	}
	n = read_cb(cb_arg, tmp, len);
	if (n != (ssize_t)len || !pmc_hostname_valid(tmp, len)) {
		LOG_WRN("stored hostname unreadable or invalid - ignored");
		return 0;
	}
	if (apply(tmp, len) == 0) {
		s_provisioned = true;
		LOG_INF("hostname %s from NVS", net_hostname_get());
	}
	return 0;
}

/* Loaded by the settings_load_subtree("pmc") in persist.c, like the token. */
SETTINGS_STATIC_HANDLER_DEFINE(pmc_host, PMC_HOST_KEY, NULL, host_set, NULL,
			       NULL);

/* ---------------------------------------------------------------- shell -- */

static int cmd_mdnsname(const struct shell *sh, size_t argc, char **argv)
{
	ARG_UNUSED(argc);
	ARG_UNUSED(argv);

	shell_print(sh, "project    %s", PMC_PROJECT_ID);
	shell_print(sh, "hostname   %s  (%s)", net_hostname_get(),
		    s_provisioned ? "provisioned in NVS" : "compiled default");
	shell_print(sh, "resolves   %s.local  (mDNS names are case-insensitive)",
		    net_hostname_get());
	shell_print(sh, "No _http._tcp service record is advertised.");
	return 0;
}

static int cmd_mdnsname_set(const struct shell *sh, size_t argc, char **argv)
{
	const char *name = argv[1];
	size_t len = strlen(name);
	int rc;

	ARG_UNUSED(argc);

	if (!pmc_hostname_valid(name, len)) {
		shell_error(sh, "refused: 1..%u of a-z, 0-9 and '-', not starting "
			    "or ending with '-'", PMC_HOSTNAME_MAX);
		return -EINVAL;
	}
	/* Saved before it is applied, so the board never answers to a name
	 * that will be gone after the next reset.
	 */
	rc = settings_save_one(PMC_HOST_KEY, name, len);
	if (rc != 0) {
		shell_error(sh, "could not save: %d", rc);
		return rc;
	}
	rc = apply(name, len);
	if (rc != 0) {
		shell_error(sh, "saved, but could not apply until reboot: %d", rc);
		return rc;
	}
	s_provisioned = true;
	shell_print(sh, "hostname %s, stored in NVS; answers to %s.local now",
		    net_hostname_get(), net_hostname_get());
	return 0;
}

static int cmd_mdnsname_clear(const struct shell *sh, size_t argc,
			      char **argv)
{
	int rc;

	ARG_UNUSED(argc);
	ARG_UNUSED(argv);

	rc = settings_delete(PMC_HOST_KEY);
	if (rc != 0) {
		shell_error(sh, "could not clear: %d", rc);
		return rc;
	}
	rc = apply(CONFIG_NET_HOSTNAME, sizeof(CONFIG_NET_HOSTNAME) - 1U);
	if (rc != 0) {
		shell_error(sh, "cleared, but could not apply until reboot: %d", rc);
		return rc;
	}
	s_provisioned = false;
	shell_print(sh, "cleared; answers to the compiled default %s.local",
		    net_hostname_get());
	return 0;
}

SHELL_STATIC_SUBCMD_SET_CREATE(sub_mdnsname,
	SHELL_CMD_ARG(set, NULL,
		      "Store a hostname in NVS and answer to it now: "
		      "mdnsname set <name>", cmd_mdnsname_set, 2, 0),
	SHELL_CMD_ARG(clear, NULL,
		      "Forget the stored hostname; answer to the compiled default",
		      cmd_mdnsname_clear, 1, 0),
	SHELL_SUBCMD_SET_END);

SHELL_CMD_REGISTER(mdnsname, &sub_mdnsname,
		   "The mDNS name this board answers to, and its project.",
		   cmd_mdnsname);
