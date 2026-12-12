/*
 * The CANopen SDO server and object dictionary, as a pure function.
 *
 * SPDX-License-Identifier: MIT
 * Written by Noah Christian (C) 2026
 *
 * The logic and its comments moved here from canopen.c unchanged; see
 * co_sdo.h for why.
 */
#include <string.h>

#include "co_sdo.h"

static void put_le16(uint16_t v, uint8_t *p)
{
	p[0] = (uint8_t)v;
	p[1] = (uint8_t)(v >> 8);
}

static void put_le32(uint32_t v, uint8_t *p)
{
	p[0] = (uint8_t)v;
	p[1] = (uint8_t)(v >> 8);
	p[2] = (uint8_t)(v >> 16);
	p[3] = (uint8_t)(v >> 24);
}

static uint16_t get_le16(const uint8_t *p)
{
	return (uint16_t)(p[0] | ((uint16_t)p[1] << 8));
}

static enum pmc_co_sdo_result abort_frame(uint16_t idx, uint8_t sub,
					  uint32_t code, uint8_t d[8])
{
	d[0] = CO_SCS_ABORT;
	put_le16(idx, &d[1]);
	d[3] = sub;
	put_le32(code, &d[4]);
	return PMC_CO_SDO_ABORT;
}

/*
 * The command byte for an expedited upload response carries the number of
 * UNUSED bytes in bits 3..2, not the number of used ones. So four bytes is
 * 0x43 and one byte is 0x4F, which reads backwards and is a place to get it
 * wrong once.
 */
static uint8_t upload_cmd(uint8_t len)
{
	return (uint8_t)(CO_SCS_UPLOAD | 0x03U | ((4U - len) << 2));
}

/* Returns the width in bytes, or 0 for an object this node does not have. */
static uint8_t od_read(const struct pmc_co_od *od, uint16_t idx, uint8_t sub,
		       uint32_t *val, uint32_t *abort)
{
	*abort = CO_ABORT_NO_OBJECT;

	switch (idx) {
	case CO_OD_DEVICE_TYPE:
		if (sub != 0U) { *abort = CO_ABORT_NO_SUB; return 0; }
		*val = CO_DEVICE_TYPE;
		return 4;

	case CO_OD_ERROR_REG:
		if (sub != 0U) { *abort = CO_ABORT_NO_SUB; return 0; }
		/*
		 * Always zero, and that is not a stub: the error register's
		 * bit 0 means "a generic error is present", and this node has
		 * no error state to report through CANopen. Reporting a
		 * fabricated bit would be worse than reporting none.
		 */
		*val = 0;
		return 1;

	case CO_OD_HB_TIME:
		if (sub != 0U) { *abort = CO_ABORT_NO_SUB; return 0; }
		*val = od->hb_ms;
		return 2;

	case CO_OD_IDENTITY:
		switch (sub) {
		case 0: *val = 4;               return 1;
		case 1: *val = CO_VENDOR_ID;    return 4;
		case 2: *val = CO_PRODUCT_CODE; return 4;
		case 3: *val = od->revision;    return 4;
		case 4: *val = od->serial;      return 4;
		default: *abort = CO_ABORT_NO_SUB; return 0;
		}

	default:
		return 0;
	}
}

static enum pmc_co_sdo_result sdo_upload(const struct pmc_co_od *od,
					 uint16_t idx, uint8_t sub,
					 uint8_t d[8])
{
	uint32_t val = 0, abort = 0;
	const uint8_t len = od_read(od, idx, sub, &val, &abort);

	if (len == 0U) {
		return abort_frame(idx, sub, abort, d);
	}

	memset(d, 0, 8);
	d[0] = upload_cmd(len);
	put_le16(idx, &d[1]);
	d[3] = sub;
	put_le32(val, &d[4]);   /* little endian, and only `len` of it is
				   meaningful - the rest is padding the
				   size bits above already accounted for */
	return PMC_CO_SDO_ANSWER;
}

static enum pmc_co_sdo_result sdo_download(struct pmc_co_od *od,
					   uint16_t idx, uint8_t sub,
					   const uint8_t *d, uint8_t dlc,
					   uint8_t resp[8], bool *hb_written)
{
	/*
	 * ONE WRITABLE OBJECT: the producer heartbeat time. Everything else in
	 * the dictionary is a constant, and a node that accepts a write it
	 * then ignores is the worst of the three possible behaviors.
	 */
	if (idx != CO_OD_HB_TIME) {
		uint32_t throwaway = 0, abort = 0;

		/* Does it exist at all? "Read-only" and "no such object" are
		   different answers and a client acts differently on each. */
		return abort_frame(idx, sub,
				   od_read(od, idx, sub, &throwaway, &abort) != 0U
					   ? CO_ABORT_READONLY : abort,
				   resp);
	}
	if (sub != 0U) {
		return abort_frame(idx, sub, CO_ABORT_NO_SUB, resp);
	}
	if (dlc < 6U) {
		return abort_frame(idx, sub, CO_ABORT_LENGTH, resp);
	}

	/*
	 * EXPEDITED ONLY. Bit 1 of the command byte is the expedited flag; a
	 * client that opens a segmented download of a two-byte object is
	 * doing something legal that this node cannot follow, and saying so
	 * is better than taking the first four bytes and hoping.
	 */
	if ((d[0] & 0x02U) == 0U) {
		return abort_frame(idx, sub, CO_ABORT_CS, resp);
	}

	/* UNSIGNED16, so the two bytes the client sent are the whole value and
	   there is no range left to check. */
	od->hb_ms = get_le16(&d[4]);
	*hb_written = true;

	memset(resp, 0, 8);
	resp[0] = CO_SCS_DOWNLOAD;
	put_le16(idx, &resp[1]);
	resp[3] = sub;
	return PMC_CO_SDO_ANSWER;
}

enum pmc_co_sdo_result pmc_co_sdo_serve(struct pmc_co_od *od, bool stopped,
					const uint8_t *req, uint8_t dlc,
					uint8_t resp[8], bool *hb_written)
{
	uint16_t idx;
	uint8_t sub, ccs;

	*hb_written = false;

	/*
	 * SDO IS NOT AVAILABLE IN THE STOPPED STATE, per CiA 301: a stopped
	 * node answers NMT and produces its heartbeat, and nothing else. So
	 * this returns without a reply rather than aborting - an abort would
	 * be a reply, and the whole point of the state is that there is none.
	 */
	if (stopped) {
		return PMC_CO_SDO_SILENT;
	}

	if (dlc < 4U) {
		/* Too short to carry an index, so there is nothing to name in
		   an abort. Dropped, and counted as a refused request. */
		return PMC_CO_SDO_SILENT;
	}

	ccs = req[0] & 0xE0U;
	idx = get_le16(&req[1]);
	sub = req[3];

	if (ccs == CO_CCS_UPLOAD) {
		return sdo_upload(od, idx, sub, resp);
	}
	if (ccs == CO_CCS_DOWNLOAD) {
		return sdo_download(od, idx, sub, req, dlc, resp, hb_written);
	}
	/* Segmented transfer, block transfer and abort-from-client all
	   land here. Named by code rather than ignored, so a client
	   gets a diagnosis instead of a timeout. */
	return abort_frame(idx, sub, CO_ABORT_CS, resp);
}
