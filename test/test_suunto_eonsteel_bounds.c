// AI-generated (Claude)
/*
 * Synthetic, malformed Suunto EON Steel/Core dive files: no device logs or
 * identifying data.
 *
 * Checks that the EON Steel parser stays within the dive data in two places
 * outside the record payloads. The text of a descriptor must be read only up
 * to its declared length, even if it is not followed by a NUL byte. The debug
 * hex dumps of bad entries and unknown records must not include bytes past
 * the end of the data. Their sizes are taken from the log messages
 * ("<prefix>: size=<n>, data=..."), so these checks need a build with
 * logging. A read past the end of the data is also caught by the sanitizer
 * build.
 *
 * See https://github.com/subsurface/libdc/pull/158
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <libdivecomputer/context.h>
#include <libdivecomputer/descriptor.h>
#include <libdivecomputer/iterator.h>
#include <libdivecomputer/parser.h>

#define VENTILATION_FIELD "Average gas consumption [L/min]"

/* Type ids of the descriptors in the synthetic dive files. */
#define T_DATETIME    1
#define T_VENTILATION 2
#define T_UNKNOWN     3

#define DATETIME_PTH  "<PTH>sml.DeviceLog.Header.DateTime"
#define DATETIME_DESC DATETIME_PTH "\n<FRM>utf8"
#define VENTILATION_DESC \
	"<PTH>sml.DeviceLog.Header.Ventilation.Avg\n" \
	"<FRM>uint16,precision=6\n" \
	"<MOD>x/6000000,y/6000000"

static const char datetime[] = "2000-01-01T12:00:00";
static const unsigned char ventilation[2] = {0x7C, 0x06}; /* 1660, 16.6 l/min */

/* The hex dumps of traverse_entry(), by the prefix of their log message. */
enum { NEXT, BAD, LENFF, LAST, THIS, NDUMPS };
static const char *const dump_prefix[NDUMPS] = {"next", "bad", "len-ff", "last", "this"};
static const int no_dumps[NDUMPS] = {-1, -1, -1, -1, -1};

typedef struct blob_t {
	unsigned char data[512];
	unsigned int size;
} blob_t;

/* The log messages of one parse: their number and the size of each dump. */
typedef struct log_t {
	unsigned int messages;
	int size[NDUMPS];
} log_t;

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

static void
logfunc (dc_context_t *context, dc_loglevel_t loglevel, const char *file, unsigned int line, const char *function, const char *message, void *userdata)
{
	log_t *log = (log_t *) userdata;
	unsigned int i;

	(void) context; (void) loglevel; (void) file; (void) line; (void) function;

	log->messages++;
	for (i = 0; i < NDUMPS; i++) {
		size_t len = strlen (dump_prefix[i]);
		if (strncmp (message, dump_prefix[i], len) == 0 && strncmp (message + len, ": size=", 7) == 0)
			log->size[i] = atoi (message + len + 7);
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
 * Start a dive file the way suunto_eonsteel_device_foreach() hands it to
 * the parser: the 4-byte time from the file name, "SBEM" and four NUL bytes.
 */
static void
put_head (blob_t *blob)
{
	static const unsigned char head[12] = {0, 0, 0, 0, 'S', 'B', 'E', 'M', 0, 0, 0, 0};

	blob->size = 0;
	put (blob, head, sizeof (head));
}

/*
 * Append a descriptor entry: a NUL byte, the length of the rest of the
 * entry (16-bit type id, text and the byte after it), the type id, the
 * text and the byte after it, which is a NUL in the dive files of the
 * device.
 */
static void
put_descriptor (blob_t *blob, unsigned int type, const char *text, unsigned char after)
{
	unsigned int len = (unsigned int) strlen (text);
	unsigned char head[4] = {0, (unsigned char) (len + 3), type & 0xFF, (type >> 8) & 0xFF};

	put (blob, head, sizeof (head));
	put (blob, text, len);
	put (blob, &after, 1);
}

/* Append a data record: type id, length and value. */
static void
put_record (blob_t *blob, unsigned int type, const void *value, unsigned int size)
{
	unsigned char head[2] = {(unsigned char) type, (unsigned char) size};

	put (blob, head, sizeof (head));
	put (blob, value, size);
}

/* Append a data record with the length as 0xFF and a 32-bit length. */
static void
put_record_ff (blob_t *blob, unsigned int type, const void *value, unsigned int size)
{
	unsigned char head[6] = {(unsigned char) type, 0xFF,
		size & 0xFF, (size >> 8) & 0xFF, (size >> 16) & 0xFF, (size >> 24) & 0xFF};

	put (blob, head, sizeof (head));
	put (blob, value, size);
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

/* Check that a string field has the expected value, or isn't there if NULL. */
static void
check_field (const char *label, const char *field, const char *value, int found, const char *expected)
{
	char name[160];

	if (expected) {
		snprintf (name, sizeof (name), "%s: %s \"%s\", expected \"%s\"", label, field,
			found ? value : "(no field)", expected);
		check (name, found == 1 && strcmp (value, expected) == 0);
	} else {
		snprintf (name, sizeof (name), "%s: %s present, expected no field", label, field);
		check (name, found == 0);
	}
}

/*
 * Parse one dive and check its "Dive ID" and consumption fields (expected
 * value, or NULL if there must be no such field). With logging, also check
 * the size of each hex dump (-1 if there must be none).
 */
static void
check_dive (dc_context_t *context, log_t *log, int logging, dc_descriptor_t *descriptor, const char *label, const blob_t *blob,
	const char *diveid, const char *consumption, const int dumps[NDUMPS])
{
	char name[160];
	char diveid_value[64] = "", consumption_value[64] = "";
	int diveid_found = 0, consumption_found = 0;
	dc_parser_t *parser = NULL;
	dc_field_string_t str;
	unsigned int idx;

	memset (log, 0, sizeof (*log));
	for (idx = 0; idx < NDUMPS; idx++)
		log->size[idx] = -1;

	snprintf (name, sizeof (name), "%s: create parser", label);
	check (name, dc_parser_new2 (&parser, context, descriptor, blob->data, blob->size) == DC_STATUS_SUCCESS);
	if (parser == NULL)
		return;

	for (idx = 0; ; idx++) {
		memset (&str, 0, sizeof (str));
		if (dc_parser_get_field (parser, DC_FIELD_STRING, idx, &str) != DC_STATUS_SUCCESS)
			break;
		if (str.desc && str.value && strcmp (str.desc, "Dive ID") == 0) {
			diveid_found++;
			snprintf (diveid_value, sizeof (diveid_value), "%s", str.value);
		}
		if (str.desc && str.value && strcmp (str.desc, VENTILATION_FIELD) == 0) {
			consumption_found++;
			snprintf (consumption_value, sizeof (consumption_value), "%s", str.value);
		}
		free ((void *) str.value);
	}

	check_field (label, "Dive ID", diveid_value, diveid_found, diveid);
	check_field (label, "consumption", consumption_value, consumption_found, consumption);

	if (logging) {
		for (idx = 0; idx < NDUMPS; idx++) {
			snprintf (name, sizeof (name), "%s: \"%s\" dump size %d, expected %d", label,
				dump_prefix[idx], log->size[idx], dumps[idx]);
			check (name, log->size[idx] == dumps[idx]);
		}
	}

	snprintf (name, sizeof (name), "%s: destroy parser", label);
	check (name, dc_parser_destroy (parser) == DC_STATUS_SUCCESS);
}

int
main (void)
{
	static const unsigned char bad_first_byte[5] = {1, 2, 3, 4, 5};
	static const unsigned char no_angle_bracket[5] = {0, 3, 5, 0, 'X'};
	static const unsigned char unknown_record[1] = {0};
	static const int next_dump[NDUMPS] = {5, -1, -1, -1, -1};
	static const int bad_dump[NDUMPS] = {-1, 5, -1, -1, -1};
	static const int lenff_dump[NDUMPS] = {-1, -1, 6, -1, -1};
	static const int unknown_dumps[NDUMPS] = {-1, -1, -1, 7, 3};
	dc_descriptor_t *descriptor = eoncore_descriptor ();
	dc_context_t *context = NULL;
	dc_parser_t *parser = NULL;
	log_t log;
	int logging;
	blob_t blob;

	if (descriptor == NULL) {
		fprintf (stderr, "FAIL: no EON Core descriptor\n");
		return 1;
	}
	if (dc_context_new (&context) != DC_STATUS_SUCCESS) {
		fprintf (stderr, "FAIL: no context\n");
		return 1;
	}
	dc_context_set_loglevel (context, DC_LOGLEVEL_ALL);
	dc_context_set_logfunc (context, logfunc, &log);

	/* A dive file that doesn't start with an entry logs an error, unless
	 * the library was built without logging. */
	put_head (&blob);
	put (&blob, bad_first_byte, sizeof (bad_first_byte));
	memset (&log, 0, sizeof (log));
	if (dc_parser_new2 (&parser, context, descriptor, blob.data, blob.size) == DC_STATUS_SUCCESS)
		dc_parser_destroy (parser);
	logging = log.messages != 0;
	if (!logging)
		fprintf (stderr, "No log messages, so the hex dump sizes are not checked.\n");

	/*
	 * The DateTime descriptor has only its path, and the byte after it is
	 * not a NUL. Reading the text past its length would append that byte
	 * and the following DateTime record to the path.
	 */
	put_head (&blob);
	put_descriptor (&blob, T_DATETIME, DATETIME_PTH, 'X');
	put_record (&blob, T_DATETIME, datetime, sizeof (datetime));
	check_dive (context, &log, logging, descriptor, "descriptor without NUL", &blob, datetime, NULL, no_dumps);

	/* The same at the end of the dive file. */
	put_head (&blob);
	put_descriptor (&blob, T_DATETIME, DATETIME_DESC, 0);
	put_record (&blob, T_DATETIME, datetime, sizeof (datetime));
	put_descriptor (&blob, T_VENTILATION, VENTILATION_DESC, 'X');
	check_dive (context, &log, logging, descriptor, "descriptor without NUL at the end", &blob, datetime, NULL, no_dumps);

	/* The first entry doesn't start with a NUL byte: 5 bytes are left. */
	put_head (&blob);
	put (&blob, bad_first_byte, sizeof (bad_first_byte));
	check_dive (context, &log, logging, descriptor, "bad entry", &blob, NULL, NULL, next_dump);

	/* The descriptor text doesn't start with '<': 5 bytes are left. */
	put_head (&blob);
	put (&blob, no_angle_bracket, sizeof (no_angle_bracket));
	check_dive (context, &log, logging, descriptor, "bad descriptor", &blob, NULL, NULL, bad_dump);

	/* The last record has its length as 0xFF and 32 bits: the length and
	 * the value are 6 bytes. */
	put_head (&blob);
	put_descriptor (&blob, T_VENTILATION, VENTILATION_DESC, 0);
	put_record_ff (&blob, T_VENTILATION, ventilation, sizeof (ventilation));
	check_dive (context, &log, logging, descriptor, "32-bit length", &blob, NULL, "16.6", lenff_dump);

	/* The last record has no descriptor: 3 bytes are left from it, and 7
	 * from the record before it. */
	put_head (&blob);
	put_descriptor (&blob, T_DATETIME, DATETIME_DESC, 0);
	put_descriptor (&blob, T_VENTILATION, VENTILATION_DESC, 0);
	put_record (&blob, T_DATETIME, datetime, sizeof (datetime));
	put_record (&blob, T_VENTILATION, ventilation, sizeof (ventilation));
	put_record (&blob, T_UNKNOWN, unknown_record, sizeof (unknown_record));
	check_dive (context, &log, logging, descriptor, "unknown record", &blob, datetime, "16.6", unknown_dumps);

	dc_context_free (context);
	dc_descriptor_free (descriptor);

	return failures != 0;
}
