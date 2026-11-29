// AI-generated (Claude)
/*
 * Synthetic Suunto EON Steel/Core dive file: no device logs or identifying data.
 *
 * Checks the deco samples of the EON Steel parser. Every sample group holds
 * a NoDecTime (NDL) and a Ceiling field. A zero ceiling must not be reported
 * as a deco stop when the same sample has a valid NDL, because applications
 * such as Subsurface then treat the NDL as zero. A positive ceiling, and a
 * zero ceiling without a valid NDL, are still reported as deco stops.
 */
#include <math.h>
#include <stdio.h>
#include <string.h>

#include <libdivecomputer/descriptor.h>
#include <libdivecomputer/iterator.h>
#include <libdivecomputer/parser.h>

/* Type ids of the descriptors in the synthetic dive file. */
#define T_TIME    1
#define T_DEPTH   2
#define T_NDL     3
#define T_CEILING 4
#define T_GROUP   5	/* time, depth, NDL, ceiling */
#define T_REORDER 6	/* time, depth, ceiling, NDL */

#define NOT_PRESENT 0xFFFF
#define NSAMPLES 4

typedef struct blob_t {
	unsigned char data[1024];
	unsigned int size;
} blob_t;

/* What the parser reported for one sample. */
typedef struct result_t {
	unsigned int nndl;
	unsigned int ndl;
	unsigned int ndecostop;
	unsigned int decotime;
	double decodepth;
} result_t;

typedef struct collect_t {
	int current;
	result_t samples[NSAMPLES];
} collect_t;

static int failures = 0;

/* Report a failed check without stopping, so that all failures are listed. */
static void
check (const char *name, int condition)
{
	if (!condition) {
		fprintf (stderr, "FAIL: %s\n", name);
		failures++;
	}
}

/* Append raw bytes to the dive file. */
static void
put (blob_t *blob, const void *data, unsigned int size)
{
	memcpy (blob->data + blob->size, data, size);
	blob->size += size;
}

/*
 * Append a descriptor entry: a NUL byte, the length of the rest of the
 * entry (16-bit type id, text and its terminating NUL), the type id and
 * the text.
 */
static void
put_descriptor (blob_t *blob, unsigned int type, const char *text)
{
	unsigned int len = (unsigned int) strlen (text) + 1;
	unsigned char head[4] = {0, (unsigned char) (len + 2), type & 0xFF, (type >> 8) & 0xFF};

	put (blob, head, sizeof (head));
	put (blob, text, len);
}

/* Append a sample record of four little-endian 16-bit fields. */
static void
put_sample (blob_t *blob, unsigned int type, unsigned int a, unsigned int b, unsigned int c, unsigned int d)
{
	unsigned int values[4] = {a, b, c, d};
	unsigned char record[2 + 8] = {(unsigned char) type, 8};

	for (unsigned int i = 0; i < 4; i++) {
		record[2 + 2 * i] = values[i] & 0xFF;
		record[3 + 2 * i] = (values[i] >> 8) & 0xFF;
	}
	put (blob, record, sizeof (record));
}

/*
 * Build a dive file the way suunto_eonsteel_device_foreach() hands it to
 * the parser: the 4-byte time from the file name, "SBEM" and four NUL
 * bytes, then the sample descriptors, two groups and four samples.
 */
static void
build_dive (blob_t *blob)
{
	static const unsigned char head[12] = {0, 0, 0, 0, 'S', 'B', 'E', 'M', 0, 0, 0, 0};

	blob->size = 0;
	put (blob, head, sizeof (head));
	put_descriptor (blob, T_TIME,
		"<PTH>sml.DeviceLog.Samples+Sample.Time\n"
		"<FRM>duint16,precision=3");
	put_descriptor (blob, T_DEPTH,
		"<PTH>sml.DeviceLog.Samples.Sample.Depth\n"
		"<FRM>uint16,precision=2,nillable=65535");
	put_descriptor (blob, T_NDL,
		"<PTH>sml.DeviceLog.Samples.Sample.NoDecTime\n"
		"<FRM>int16,nillable=-1");
	put_descriptor (blob, T_CEILING,
		"<PTH>sml.DeviceLog.Samples.Sample.Ceiling\n"
		"<FRM>uint16,precision=2,nillable=65535");
	put_descriptor (blob, T_GROUP, "<GRP>1,2,3,4");
	put_descriptor (blob, T_REORDER, "<GRP>1,2,4,3");

	/* 0: no deco, NDL 100 min, zero ceiling. */
	put_sample (blob, T_GROUP, 10000, 1000, 6000, 0);
	/* 1: deco, no NDL, ceiling 3 m. */
	put_sample (blob, T_GROUP, 10000, 3000, NOT_PRESENT, 300);
	/* 2: end of deco, no NDL yet, zero ceiling. */
	put_sample (blob, T_GROUP, 10000, 500, NOT_PRESENT, 0);
	/* 3: no deco, ceiling before the NDL in the group. */
	put_sample (blob, T_REORDER, 10000, 500, 0, 3000);
}

/* Collect the NDL and deco stop samples per sample. */
static void
sample_cb (dc_sample_type_t type, const dc_sample_value_t *value, void *userdata)
{
	collect_t *collect = (collect_t *) userdata;
	result_t *result;

	if (type == DC_SAMPLE_TIME) {
		collect->current++;
		return;
	}
	if (type != DC_SAMPLE_DECO || collect->current < 0 || collect->current >= NSAMPLES)
		return;

	result = &collect->samples[collect->current];
	if (value->deco.type == DC_DECO_NDL) {
		result->nndl++;
		result->ndl = value->deco.time;
	} else if (value->deco.type == DC_DECO_DECOSTOP) {
		result->ndecostop++;
		result->decotime = value->deco.time;
		result->decodepth = value->deco.depth;
	}
}

/* Find the "EON Core" descriptor of the Suunto EON Steel family. */
static dc_descriptor_t *
eoncore_descriptor (void)
{
	dc_iterator_t *iterator = NULL;
	dc_descriptor_t *descriptor = NULL;
	dc_descriptor_t *item = NULL;

	if (dc_descriptor_iterator (&iterator) != DC_STATUS_SUCCESS)
		return NULL;

	while (dc_iterator_next (iterator, &item) == DC_STATUS_SUCCESS) {
		if (dc_descriptor_get_type (item) == DC_FAMILY_SUUNTO_EONSTEEL &&
			strcmp (dc_descriptor_get_product (item), "EON Core") == 0) {
			descriptor = item;
			break;
		}
		dc_descriptor_free (item);
	}

	dc_iterator_free (iterator);

	return descriptor;
}

int
main (void)
{
	blob_t blob;
	collect_t collect;
	dc_descriptor_t *descriptor = eoncore_descriptor ();
	dc_parser_t *parser = NULL;
	const result_t *s = collect.samples;

	if (descriptor == NULL) {
		fprintf (stderr, "FAIL: no EON Core descriptor\n");
		return 1;
	}

	build_dive (&blob);
	check ("create parser", dc_parser_new2 (&parser, NULL, descriptor, blob.data, blob.size) == DC_STATUS_SUCCESS);
	if (parser == NULL) {
		dc_descriptor_free (descriptor);
		return 1;
	}

	memset (&collect, 0, sizeof (collect));
	collect.current = -1;
	check ("samples", dc_parser_samples_foreach (parser, sample_cb, &collect) == DC_STATUS_SUCCESS);
	check ("sample count", collect.current == NSAMPLES - 1);

	check ("no deco: NDL", s[0].nndl == 1 && s[0].ndl == 6000);
	check ("no deco: no deco stop", s[0].ndecostop == 0);

	check ("deco: no NDL", s[1].nndl == 0);
	check ("deco: deco stop", s[1].ndecostop == 1 && s[1].decotime == 60 && fabs (s[1].decodepth - 3.0) < 0.001);

	check ("end of deco: no NDL", s[2].nndl == 0);
	check ("end of deco: zero deco stop", s[2].ndecostop == 1 && s[2].decotime == 0 && s[2].decodepth == 0.0);

	check ("reordered: NDL", s[3].nndl == 1 && s[3].ndl == 3000);
	check ("reordered: no deco stop", s[3].ndecostop == 0);

	check ("destroy parser", dc_parser_destroy (parser) == DC_STATUS_SUCCESS);
	dc_descriptor_free (descriptor);

	return failures != 0;
}
