/*
 * The CANopen SDO server and object dictionary, as a pure function.
 *
 * SPDX-License-Identifier: MIT
 * Written by Noah Christian (C) 2026
 *
 * Moved out of canopen.c (2026-12-12) so that what the node ANSWERS can be
 * tested without a CAN controller: tests/unit runs it on native_sim. Plain C
 * with no Zephyr dependency. canopen.c keeps everything with a side effect -
 * the counters, the transmit, the log line, and applying a heartbeat write.
 */
#ifndef PMC_CO_SDO_H
#define PMC_CO_SDO_H

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* SDO client command specifiers, by their top three bits. */
#define CO_CCS_DOWNLOAD 0x20U   /* initiate download: the client writes */
#define CO_CCS_UPLOAD   0x40U   /* initiate upload:   the client reads  */

/* SDO server responses. */
#define CO_SCS_UPLOAD   0x40U   /* + the size bits, see upload_cmd()  */
#define CO_SCS_DOWNLOAD 0x60U
#define CO_SCS_ABORT    0x80U

/* The abort codes this node can produce, from CiA 301 table 22. */
#define CO_ABORT_CS        0x05040001UL /* command specifier not valid     */
#define CO_ABORT_READONLY  0x06010002UL /* write to a read-only object     */
#define CO_ABORT_NO_OBJECT 0x06020000UL /* the object does not exist       */
#define CO_ABORT_LENGTH    0x06070010UL /* data type or length mismatch    */
#define CO_ABORT_NO_SUB    0x06090011UL /* the sub-index does not exist    */

/*
 * The object dictionary, in full. Five entries, all mandatory in CiA 301,
 * and one of them writable.
 *
 * 0x1008 (manufacturer device name) IS ABSENT ON PURPOSE. It is a string,
 * strings longer than four bytes need a SEGMENTED transfer, and segmented
 * transfer is the first of the parts this node does not implement. An object
 * that exists but cannot be read is worse than one that is honestly missing:
 * a tool reading it would get an abort from the middle of a transfer rather
 * than "no such object", which is a harder thing to diagnose than an absence.
 */
#define CO_OD_DEVICE_TYPE  0x1000U
#define CO_OD_ERROR_REG    0x1001U
#define CO_OD_HB_TIME      0x1017U
#define CO_OD_IDENTITY     0x1018U

/*
 * DEVICE TYPE ZERO, WHICH IS A CLAIM AND NOT A PLACEHOLDER. 0x1000 carries
 * the CiA device profile a node conforms to - 401 for a generic I/O module,
 * which is what this board would be if anything here conformed to it. It does
 * not: there are no PDOs and no profile object dictionary. Zero means "no
 * standardized device profile", which is exactly true, and writing 0x191 here
 * would make a scanner report a DS-401 module that then answers none of the
 * profile's objects.
 */
#define CO_DEVICE_TYPE 0UL

/*
 * VENDOR ID ZERO, FOR THE SAME REASON. Vendor identifiers are assigned by
 * CiA and none has been assigned to this project. A made-up number is not a
 * harmless placeholder: the space is real and somebody owns whatever gets
 * invented.
 *
 * The product code is ASCII 'PMCE' so it is legible in a tool's hex view, and
 * it is vendor-specific - with vendor id zero it identifies this firmware on
 * this bench and claims nothing globally.
 */
#define CO_VENDOR_ID    0UL
#define CO_PRODUCT_CODE 0x504D4345UL  /* 'P' 'M' 'C' 'E' */

/* The dictionary's values that are not constants. */
struct pmc_co_od {
	uint16_t hb_ms;      /* 0x1017, the one writable object */
	uint32_t revision;   /* 0x1018 sub 3 */
	uint32_t serial;     /* 0x1018 sub 4 */
};

enum pmc_co_sdo_result {
	PMC_CO_SDO_SILENT,   /* no reply: stopped, or too short to name */
	PMC_CO_SDO_ANSWER,   /* resp holds a successful response */
	PMC_CO_SDO_ABORT,    /* resp holds an abort */
};

/*
 * Serve one SDO request of `dlc` bytes. On ANSWER or ABORT, `resp` holds the
 * eight bytes to send on 0x580 + node. A successful write of 0x1017 updates
 * od->hb_ms and sets *hb_written; the caller applies it.
 */
enum pmc_co_sdo_result pmc_co_sdo_serve(struct pmc_co_od *od, bool stopped,
					const uint8_t *req, uint8_t dlc,
					uint8_t resp[8], bool *hb_written);

#ifdef __cplusplus
}
#endif

#endif /* PMC_CO_SDO_H */
