/*
 * pmc_co_sdo_serve(): the CANopen object dictionary, as a client sees it.
 * Each request is the eight bytes a master sends to 0x600 + node, and each
 * check is against the eight bytes CiA 301 says come back on 0x580 + node.
 *
 * SPDX-License-Identifier: MIT
 */
#include <string.h>

#include <zephyr/ztest.h>

#include "co_sdo.h"

static struct pmc_co_od od;
static uint8_t resp[8];
static bool hb;

static void before(void *f)
{
	ARG_UNUSED(f);
	od = (struct pmc_co_od){ .hb_ms = 1000, .revision = 0x00090002,
				 .serial = 0xCAFEF00D };
	memset(resp, 0xEE, sizeof(resp));
	hb = true;   /* must be cleared by every call */
}

static enum pmc_co_sdo_result upload(uint16_t idx, uint8_t sub)
{
	const uint8_t req[8] = { 0x40, (uint8_t)idx, (uint8_t)(idx >> 8), sub };

	return pmc_co_sdo_serve(&od, false, req, 8, resp, &hb);
}

static enum pmc_co_sdo_result download(uint8_t cmd, uint16_t idx, uint8_t sub,
				       uint16_t val, uint8_t dlc)
{
	const uint8_t req[8] = { cmd, (uint8_t)idx, (uint8_t)(idx >> 8), sub,
				 (uint8_t)val, (uint8_t)(val >> 8) };

	return pmc_co_sdo_serve(&od, false, req, dlc, resp, &hb);
}

static uint32_t le32(const uint8_t *p)
{
	return p[0] | (p[1] << 8) | (p[2] << 16) | ((uint32_t)p[3] << 24);
}

static void expect_abort(uint16_t idx, uint8_t sub, uint32_t code)
{
	zassert_equal(resp[0], CO_SCS_ABORT);
	zassert_equal(resp[1] | (resp[2] << 8), idx, "abort names the index");
	zassert_equal(resp[3], sub, "abort names the sub-index");
	zassert_equal(le32(&resp[4]), code, "abort code 0x%08x", le32(&resp[4]));
}

static void expect_value(uint16_t idx, uint8_t sub, uint8_t cmd, uint32_t val)
{
	zassert_equal(resp[0], cmd, "command byte 0x%02x", resp[0]);
	zassert_equal(resp[1] | (resp[2] << 8), idx);
	zassert_equal(resp[3], sub);
	zassert_equal(le32(&resp[4]), val, "value 0x%08x", le32(&resp[4]));
}

/* The size bits count UNUSED bytes: 4 bytes is 0x43, 2 is 0x4B, 1 is 0x4F. */
ZTEST(co_sdo, test_every_object_reads_with_its_width)
{
	zassert_equal(upload(CO_OD_DEVICE_TYPE, 0), PMC_CO_SDO_ANSWER);
	expect_value(CO_OD_DEVICE_TYPE, 0, 0x43, 0);

	zassert_equal(upload(CO_OD_ERROR_REG, 0), PMC_CO_SDO_ANSWER);
	expect_value(CO_OD_ERROR_REG, 0, 0x4F, 0);

	zassert_equal(upload(CO_OD_HB_TIME, 0), PMC_CO_SDO_ANSWER);
	expect_value(CO_OD_HB_TIME, 0, 0x4B, 1000);

	zassert_equal(upload(CO_OD_IDENTITY, 0), PMC_CO_SDO_ANSWER);
	expect_value(CO_OD_IDENTITY, 0, 0x4F, 4);
	zassert_equal(upload(CO_OD_IDENTITY, 1), PMC_CO_SDO_ANSWER);
	expect_value(CO_OD_IDENTITY, 1, 0x43, 0);
	zassert_equal(upload(CO_OD_IDENTITY, 2), PMC_CO_SDO_ANSWER);
	expect_value(CO_OD_IDENTITY, 2, 0x43, 0x504D4345);   /* 'PMCE' */
	zassert_equal(upload(CO_OD_IDENTITY, 3), PMC_CO_SDO_ANSWER);
	expect_value(CO_OD_IDENTITY, 3, 0x43, 0x00090002);
	zassert_equal(upload(CO_OD_IDENTITY, 4), PMC_CO_SDO_ANSWER);
	expect_value(CO_OD_IDENTITY, 4, 0x43, 0xCAFEF00D);
	zassert_false(hb);
}

ZTEST(co_sdo, test_missing_objects_and_subs)
{
	/* 0x1008 is absent on purpose: a string needs segmented transfer. */
	zassert_equal(upload(0x1008, 0), PMC_CO_SDO_ABORT);
	expect_abort(0x1008, 0, CO_ABORT_NO_OBJECT);
	zassert_equal(upload(0x2000, 7), PMC_CO_SDO_ABORT);
	expect_abort(0x2000, 7, CO_ABORT_NO_OBJECT);

	zassert_equal(upload(CO_OD_IDENTITY, 5), PMC_CO_SDO_ABORT);
	expect_abort(CO_OD_IDENTITY, 5, CO_ABORT_NO_SUB);
	zassert_equal(upload(CO_OD_DEVICE_TYPE, 1), PMC_CO_SDO_ABORT);
	expect_abort(CO_OD_DEVICE_TYPE, 1, CO_ABORT_NO_SUB);
	zassert_equal(upload(CO_OD_HB_TIME, 1), PMC_CO_SDO_ABORT);
	expect_abort(CO_OD_HB_TIME, 1, CO_ABORT_NO_SUB);
}

ZTEST(co_sdo, test_heartbeat_write)
{
	/* 0x2B: expedited, size indicated, two bytes. */
	zassert_equal(download(0x2B, CO_OD_HB_TIME, 0, 250, 8),
		      PMC_CO_SDO_ANSWER);
	zassert_true(hb, "the caller was not told to apply it");
	zassert_equal(od.hb_ms, 250);
	zassert_equal(resp[0], CO_SCS_DOWNLOAD);
	zassert_equal(resp[1] | (resp[2] << 8), CO_OD_HB_TIME);
	zassert_equal(resp[3], 0);
	zassert_equal(le32(&resp[4]), 0, "the confirmation carries no data");

	/* And it reads back. */
	zassert_equal(upload(CO_OD_HB_TIME, 0), PMC_CO_SDO_ANSWER);
	expect_value(CO_OD_HB_TIME, 0, 0x4B, 250);

	/* Zero is a legal value: it turns the heartbeat off. */
	zassert_equal(download(0x2B, CO_OD_HB_TIME, 0, 0, 8), PMC_CO_SDO_ANSWER);
	zassert_equal(od.hb_ms, 0);
}

ZTEST(co_sdo, test_writes_that_must_be_refused)
{
	/* Read-only and absent are different answers. */
	zassert_equal(download(0x23, CO_OD_DEVICE_TYPE, 0, 1, 8),
		      PMC_CO_SDO_ABORT);
	expect_abort(CO_OD_DEVICE_TYPE, 0, CO_ABORT_READONLY);
	zassert_equal(download(0x23, CO_OD_IDENTITY, 2, 1, 8), PMC_CO_SDO_ABORT);
	expect_abort(CO_OD_IDENTITY, 2, CO_ABORT_READONLY);
	zassert_equal(download(0x23, 0x2000, 0, 1, 8), PMC_CO_SDO_ABORT);
	expect_abort(0x2000, 0, CO_ABORT_NO_OBJECT);
	zassert_equal(download(0x23, CO_OD_IDENTITY, 9, 1, 8), PMC_CO_SDO_ABORT);
	expect_abort(CO_OD_IDENTITY, 9, CO_ABORT_NO_SUB);

	/* 0x1017 itself: wrong sub, too short, and segmented. */
	zassert_equal(download(0x2B, CO_OD_HB_TIME, 1, 5, 8), PMC_CO_SDO_ABORT);
	expect_abort(CO_OD_HB_TIME, 1, CO_ABORT_NO_SUB);
	zassert_equal(download(0x2B, CO_OD_HB_TIME, 0, 5, 5), PMC_CO_SDO_ABORT);
	expect_abort(CO_OD_HB_TIME, 0, CO_ABORT_LENGTH);
	zassert_equal(download(0x21, CO_OD_HB_TIME, 0, 5, 8), PMC_CO_SDO_ABORT);
	expect_abort(CO_OD_HB_TIME, 0, CO_ABORT_CS);

	zassert_equal(od.hb_ms, 1000, "a refused write changed the value");
	zassert_false(hb);
}

ZTEST(co_sdo, test_unsupported_command_specifiers)
{
	/* Segment upload (0x60), block transfer (0xA0, 0xC0) and a client's
	 * own abort (0x80) are named, not ignored. */
	const uint8_t cs[] = { 0x60, 0x80, 0xA0, 0xC0, 0x00 };

	for (size_t i = 0; i < ARRAY_SIZE(cs); i++) {
		const uint8_t req[8] = { cs[i], 0x17, 0x10, 0 };

		zassert_equal(pmc_co_sdo_serve(&od, false, req, 8, resp, &hb),
			      PMC_CO_SDO_ABORT, "cs 0x%02x", cs[i]);
		expect_abort(CO_OD_HB_TIME, 0, CO_ABORT_CS);
	}
}

ZTEST(co_sdo, test_silence)
{
	const uint8_t req[8] = { 0x40, 0x00, 0x10, 0 };
	const uint8_t wr[8] = { 0x2B, 0x17, 0x10, 0, 0x05, 0x00 };

	/* Stopped: no SDO at all, not even an abort, and a write is not
	 * applied. */
	zassert_equal(pmc_co_sdo_serve(&od, true, req, 8, resp, &hb),
		      PMC_CO_SDO_SILENT);
	zassert_equal(pmc_co_sdo_serve(&od, true, wr, 8, resp, &hb),
		      PMC_CO_SDO_SILENT);
	zassert_equal(od.hb_ms, 1000);
	zassert_false(hb);

	/* Too short to carry an index: nothing to name in an abort. */
	zassert_equal(pmc_co_sdo_serve(&od, false, req, 3, resp, &hb),
		      PMC_CO_SDO_SILENT);
	zassert_equal(resp[0], 0xEE, "a silent request wrote a response");
}

ZTEST_SUITE(co_sdo, NULL, NULL, before, NULL, NULL);
