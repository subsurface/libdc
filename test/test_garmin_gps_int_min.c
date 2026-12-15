#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <libdivecomputer/descriptor.h>
#include <libdivecomputer/iterator.h>
#include <libdivecomputer/parser.h>

#define LE32(n) ((n) & 0xff), (((n) >> 8) & 0xff), (((n) >> 16) & 0xff), (((n) >> 24) & 0xff)

/*
 * A SESSION whose entry and exit lie on the 180th meridian. FIT positions
 * are signed 32-bit semicircles (2^31 is 180 degrees), so the meridian can
 * only be written as -180 degrees, which is INT_MIN.
 */
static const unsigned char messages[] = {
	0x40, 0, 0, 18, 0, 4,			/* SESSION */
	3, 4, 0x85, 4, 4, 0x85,			/* start_pos_lat, start_pos_long */
	38, 4, 0x85, 39, 4, 0x85,		/* exit_pos_lat, exit_pos_long */
	0, LE32(0x20000000u), LE32(0x80000000u),	/* 45, -180 */
	LE32(0xe0000000u), LE32(0x80000000u),		/* -45, -180 */
};

static int failures;

static void
expect (dc_parser_t *parser, const char *desc, const char *expected)
{
	dc_field_string_t str = {0};
	unsigned int i;
	int found = 0;

	for (i = 0; dc_parser_get_field (parser, DC_FIELD_STRING, i, &str) == DC_STATUS_SUCCESS; i++) {
		if (strcmp (str.desc, desc) == 0) {
			found = 1;
			if (strcmp (str.value, expected) != 0) {
				fprintf (stderr, "FAIL: %s is \"%s\", expected \"%s\"\n", desc, str.value, expected);
				failures++;
			}
		}
		free ((void *) str.value);
	}
	if (!found) {
		fprintf (stderr, "FAIL: no %s string\n", desc);
		failures++;
	}
}

int
main (void)
{
	const unsigned char header[] = {12, 0x10, 0, 0, LE32(sizeof(messages)), '.', 'F', 'I', 'T'};
	unsigned char data[sizeof(header) + sizeof(messages) + 2] = {0}; /* parser does not check CRC */
	dc_iterator_t *iterator = NULL;
	dc_descriptor_t *descriptor = NULL;
	dc_parser_t *parser = NULL;

	memcpy (data, header, sizeof(header));
	memcpy (data + sizeof(header), messages, sizeof(messages));

	if (dc_descriptor_iterator (&iterator) != DC_STATUS_SUCCESS)
		return 1;
	while (dc_iterator_next (iterator, &descriptor) == DC_STATUS_SUCCESS) {
		if (dc_descriptor_get_type (descriptor) == DC_FAMILY_GARMIN)
			break;
		dc_descriptor_free (descriptor);
		descriptor = NULL;
	}
	dc_iterator_free (iterator);
	if (!descriptor) {
		fprintf (stderr, "FAIL: no Garmin descriptor\n");
		return 1;
	}

	if (dc_parser_new2 (&parser, NULL, descriptor, data, sizeof(data)) != DC_STATUS_SUCCESS) {
		fprintf (stderr, "FAIL: create parser\n");
		dc_descriptor_free (descriptor);
		return 1;
	}
	dc_descriptor_free (descriptor);

	expect (parser, "GPS1", "45.000000, -180.000000");
	expect (parser, "GPS2", "-45.000000, -180.000000");

	dc_parser_destroy (parser);
	return failures != 0;
}
