// AI-generated (Claude)
/*
 * Synthetic Suunto EON Steel/Core dive files: no device logs or identifying data.
 *
 * Checks the average gas consumption of the EON Steel parser. With a Tank POD,
 * the dive header holds Ventilation.Avg as a uint16 in l/min * 100. The parser
 * reports it as the string field "Average gas consumption [L/min]", with the
 * plain number rounded to 0.1 l/min as its value. Dives without a Tank POD
 * have neither the descriptor nor the value, and a value of 0 or 65535 is not
 * a valid average. In those cases there must be no such field. The same goes
 * for a dive file that ends inside the Ventilation.Avg record: the parser
 * must not decode the value from bytes past the end of the data.
 *
 * See https://github.com/subsurface/subsurface/issues/5195
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <libdivecomputer/descriptor.h>
#include <libdivecomputer/iterator.h>
#include <libdivecomputer/parser.h>

#define FIELD_NAME "Average gas consumption [L/min]"

/* Type ids of the descriptors in the synthetic dive files. */
#define T_DATETIME    1
#define T_VENTILATION 2

typedef struct blob_t {
	unsigned char data[512];
	unsigned int size;
} blob_t;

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

/* Append a data record: type id, length and value. */
static void
put_record (blob_t *blob, unsigned int type, const void *value, unsigned int size)
{
	unsigned char head[2] = {(unsigned char) type, (unsigned char) size};

	put (blob, head, sizeof (head));
	put (blob, value, size);
}

/*
 * Build a dive file the way suunto_eonsteel_device_foreach() hands it to
 * the parser: the 4-byte time from the file name, "SBEM" and four NUL
 * bytes, then the descriptors and the header data. Every dive has a
 * DateTime, which the parser reports as the string field "Dive ID". The
 * Ventilation.Avg descriptor and value are only there with a Tank POD.
 */
static void
build_dive (blob_t *blob, int tankpod, unsigned int ventilation)
{
	static const unsigned char head[12] = {0, 0, 0, 0, 'S', 'B', 'E', 'M', 0, 0, 0, 0};
	static const char datetime[] = "2000-01-01T12:00:00";

	blob->size = 0;
	put (blob, head, sizeof (head));
	put_descriptor (blob, T_DATETIME,
		"<PTH>sml.DeviceLog.Header.DateTime\n"
		"<FRM>utf8");
	if (tankpod) {
		put_descriptor (blob, T_VENTILATION,
			"<PTH>sml.DeviceLog.Header.Ventilation.Avg\n"
			"<FRM>uint16,precision=6\n"
			"<MOD>x/6000000,y/6000000");
	}

	put_record (blob, T_DATETIME, datetime, sizeof (datetime));
	if (tankpod) {
		unsigned char le[2] = {ventilation & 0xFF, (ventilation >> 8) & 0xFF};
		put_record (blob, T_VENTILATION, le, sizeof (le));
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

/*
 * Parse one dive and check the consumption field: expected is its value,
 * or NULL if there must be no such field. A nonzero cut removes that many
 * bytes from the end of the dive file, which ends with the Ventilation.Avg
 * record. The "Dive ID" field must be there in every case.
 */
static void
check_dive (dc_descriptor_t *descriptor, const char *label, int tankpod, unsigned int ventilation, unsigned int cut, const char *expected)
{
	char name[128];
	blob_t blob;
	dc_parser_t *parser = NULL;
	dc_field_string_t str;
	unsigned int idx;
	int found = 0, diveid = 0;

	build_dive (&blob, tankpod, ventilation);
	blob.size -= cut;
	snprintf (name, sizeof (name), "%s: create parser", label);
	check (name, dc_parser_new2 (&parser, NULL, descriptor, blob.data, blob.size) == DC_STATUS_SUCCESS);
	if (parser == NULL)
		return;

	for (idx = 0; ; idx++) {
		memset (&str, 0, sizeof (str));
		if (dc_parser_get_field (parser, DC_FIELD_STRING, idx, &str) != DC_STATUS_SUCCESS)
			break;
		if (str.desc && strcmp (str.desc, "Dive ID") == 0)
			diveid = 1;
		if (str.desc && strcmp (str.desc, FIELD_NAME) == 0) {
			found++;
			snprintf (name, sizeof (name), "%s: value \"%s\", expected \"%s\"", label,
				str.value ? str.value : "(null)", expected ? expected : "no field");
			check (name, expected && str.value && strcmp (str.value, expected) == 0);
		}
		free ((void *) str.value);
	}

	snprintf (name, sizeof (name), "%s: Dive ID present", label);
	check (name, diveid);
	snprintf (name, sizeof (name), "%s: %s", label, expected ? "field present once" : "no field");
	check (name, found == (expected ? 1 : 0));

	snprintf (name, sizeof (name), "%s: destroy parser", label);
	check (name, dc_parser_destroy (parser) == DC_STATUS_SUCCESS);
}

int
main (void)
{
	dc_descriptor_t *descriptor = eoncore_descriptor ();

	if (descriptor == NULL) {
		fprintf (stderr, "FAIL: no EON Core descriptor\n");
		return 1;
	}

	check_dive (descriptor, "16.6 l/min", 1, 1660, 0, "16.6");
	check_dive (descriptor, "rounded", 1, 1666, 0, "16.7");
	check_dive (descriptor, "below 1 l/min", 1, 85, 0, "0.9");
	check_dive (descriptor, "no Tank POD", 0, 0, 0, NULL);
	check_dive (descriptor, "zero", 1, 0, 0, NULL);
	check_dive (descriptor, "nil", 1, 0xFFFF, 0, NULL);

	/*
	 * Dive files that end inside the Ventilation.Avg record, which is the
	 * type id, the length 2 and the two bytes of the value: one byte of the
	 * value is missing, or the length and the value.
	 */
	check_dive (descriptor, "truncated value", 1, 1660, 1, NULL);
	check_dive (descriptor, "truncated length", 1, 1660, 3, NULL);

	dc_descriptor_free (descriptor);

	return failures != 0;
}
