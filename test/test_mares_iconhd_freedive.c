#include <stdio.h>

#include <libdivecomputer/descriptor.h>
#include <libdivecomputer/iterator.h>
#include <libdivecomputer/parser.h>

#include "mares_iconhd_freedive.h"

// AI-generated (GPT-6 Sol): synthetic headers check average depth by mode.
static int
check_avgdepth (unsigned int model, unsigned int extra)
{
	unsigned char header[0xC0] = {1, 0};
	dc_iterator_t *iterator = NULL;
	dc_descriptor_t *descriptor = NULL;
	dc_descriptor_t *item = NULL;
	dc_parser_t *parser = NULL;
	double depth = 0;
	int failures = 0;

	if (dc_descriptor_iterator (&iterator) != DC_STATUS_SUCCESS)
		return 1;
	while (dc_iterator_next (iterator, &item) == DC_STATUS_SUCCESS) {
		if (dc_descriptor_get_type (item) == DC_FAMILY_MARES_ICONHD &&
			dc_descriptor_get_model (item) == model) {
			descriptor = item;
			break;
		}
	}
	dc_iterator_free (iterator);
	if (descriptor == NULL)
		return 1;

	header[0x10] = extra ? 1 : 0; // Horizon format.
	header[0x0C] = 5; // GENIUS_FREEDIVE; Horizon settings retain this offset.
	header[0x24 + extra] = 123; // 12.3 m average depth in scuba mode.
	if (dc_parser_new2 (&parser, NULL, descriptor, header, sizeof (header)) != DC_STATUS_SUCCESS) {
		dc_descriptor_free (descriptor);
		return 1;
	}
	if (dc_parser_get_field (parser, DC_FIELD_AVGDEPTH, 0, &depth) != DC_STATUS_UNSUPPORTED) {
		fprintf (stderr, "FAIL: freedive average depth for model %u\n", model);
		failures++;
	}
	dc_parser_destroy (parser);

	header[0x0C] = 0; // GENIUS_AIR.
	if (dc_parser_new2 (&parser, NULL, descriptor, header, sizeof (header)) != DC_STATUS_SUCCESS) {
		dc_descriptor_free (descriptor);
		return 1;
	}
	dc_descriptor_free (descriptor);
	if (dc_parser_get_field (parser, DC_FIELD_AVGDEPTH, 0, &depth) != DC_STATUS_SUCCESS ||
		depth != 12.3) {
		fprintf (stderr, "FAIL: scuba average depth for model %u\n", model);
		failures++;
	}
	dc_parser_destroy (parser);
	return failures;
}

static int
check (const char *name, int expected, unsigned int model, const unsigned char *header,
	unsigned int headersize, unsigned int index, unsigned int subindex,
	const unsigned char *response, unsigned int length)
{
	int actual = mares_iconhd_freedive_unavailable (model, header, headersize,
		index, subindex, response, length);
	if (actual != expected) {
		fprintf (stderr, "FAIL: %s\n", name);
		return 1;
	}
	return 0;
}

int
main (void)
{
	unsigned char header[200] = {1, 0};
	unsigned char response[16] = {0x80, 0x1E, 0x30, 0x03, 0x20, 0, 0, 8};
	int failures = 0;

	header[0x0C] = 0x25; // Settings: freedive mode 5.
	failures += check ("Sirius freedive", 1, SIRIUS, header, sizeof (header), 0x301E, 3, response, sizeof (response));
	response[1] = 0x28; // The other reported Sirius index.
	failures += check ("second Sirius freedive", 1, SIRIUS, header, sizeof (header), 0x3028, 3, response, sizeof (response));
	failures += check ("wrong index", 0, SIRIUS, header, sizeof (header), 0x301E, 3, response, sizeof (response));
	failures += check ("other model", 0, 0x1C, header, sizeof (header), 0x3028, 3, response, sizeof (response));
	failures += check ("short header", 0, SIRIUS, header, 15, 0x3028, 3, response, sizeof (response));
	failures += check ("wrong subindex", 0, SIRIUS, header, sizeof (header), 0x3028, 2, response, sizeof (response));
	failures += check ("truncated response", 0, SIRIUS, header, sizeof (header), 0x3028, 3, response, 15);
	response[7] = 9;
	failures += check ("different error response", 0, SIRIUS, header, sizeof (header), 0x3028, 3, response, sizeof (response));
	response[7] = 8;
	header[0x0C] = 0x20;
	failures += check ("scuba mode", 0, SIRIUS, header, sizeof (header), 0x3028, 3, response, sizeof (response));
	header[0x0C] = 0x25;
	header[0] = 2;
	failures += check ("unknown header type", 0, SIRIUS, header, sizeof (header), 0x3028, 3, response, sizeof (response));
	failures += check_avgdepth (0x1C, 0); // Genius.
	failures += check_avgdepth (0x2C, 8); // Horizon.
	return failures != 0;
}
