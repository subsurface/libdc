// AI-generated (GPT-6.2 Sol)
#include <stdio.h>
#include <string.h>

#include <libdivecomputer/descriptor.h>
#include <libdivecomputer/iterator.h>
#include <libdivecomputer/parser.h>

#define LE16(n) ((n) & 0xff), (((n) >> 8) & 0xff)
#define LE32(n) LE16(n), LE16((n) >> 16)
#define START 315619200u
#define OFFSET 3600u

/*
 * Synthetic FIT messages with a future DEVICE_INFO timestamp and a trailing
 * ACTIVITY timestamp at dive start. An EVENT has its own time between RECORDs.
 */
static const unsigned char messages[] = {
	0x40, 0, 0, LE16(18), 1, 2, 4, 0x86,	/* SESSION: start_time */
	0, LE32(START),
	0x41, 0, 0, LE16(23), 4,			/* DEVICE_INFO */
	253, 4, 0x86, 0, 1, 0x02, 4, 2, 0x84, 5, 2, 0x84,
	1, LE32(START + 100000), 0, LE16(123), LE16(456),
	0x42, 0, 0, LE16(20), 3,			/* RECORD */
	253, 4, 0x86, 92, 4, 0x86, 13, 1, 0x01,
	2, LE32(START), LE32(5000), 20,
	0x43, 0, 0, LE16(21), 3,			/* EVENT: depth alert */
	253, 4, 0x86, 0, 1, 0x00, 3, 4, 0x86,
	3, LE32(START + 1), 56, LE32(8),
	2, LE32(START + 2), LE32(6000), 21,
	0x44, 0, 0, LE16(34), 2,			/* ACTIVITY */
	253, 4, 0x86, 5, 4, 0x86,		/* timestamp, local_timestamp */
	4, LE32(START), LE32(START + OFFSET),
};

static int failures;

static void
check (const char *name, int condition)
{
	if (!condition) {
		fprintf (stderr, "FAIL: %s\n", name);
		failures++;
	}
}

static void
sample (dc_sample_type_t type, const dc_sample_value_t *value, void *userdata)
{
	static const struct {
		dc_sample_type_t type;
		unsigned int value;
	} expected[] = {
		{DC_SAMPLE_TIME, 1000},
		{DC_SAMPLE_DEPTH, 5},
		{DC_SAMPLE_TEMPERATURE, 20},
		{DC_SAMPLE_TIME, 2000},
		{DC_SAMPLE_EVENT, 0},
		{DC_SAMPLE_TIME, 3000},
		{DC_SAMPLE_DEPTH, 6},
		{DC_SAMPLE_TEMPERATURE, 21},
	};
	unsigned int i = (*(unsigned int *) userdata)++;

	if (i >= sizeof(expected) / sizeof(expected[0]) || type != expected[i].type) {
		fprintf (stderr, "FAIL: unexpected sample type %d at index %u\n", type, i);
		failures++;
		return;
	}

	switch (type) {
	case DC_SAMPLE_TIME:
		if (value->time != expected[i].value) {
			fprintf (stderr, "FAIL: time at index %u: %u ms, expected %u ms\n",
				i, value->time, expected[i].value);
			failures++;
		}
		break;
	case DC_SAMPLE_DEPTH:
		check ("depth value", value->depth == expected[i].value);
		break;
	case DC_SAMPLE_TEMPERATURE:
		check ("temperature value", value->temperature == expected[i].value);
		break;
	case DC_SAMPLE_EVENT:
		check ("depth alert", value->event.type == SAMPLE_EVENT_STRING &&
			value->event.name && strcmp (value->event.name, "Depth alert") == 0);
		break;
	default:
		break;
	}
}

int
main (void)
{
	const unsigned char header[] = {12, 0x10, LE16(0), LE32(sizeof(messages)), '.', 'F', 'I', 'T'};
	unsigned char data[sizeof(header) + sizeof(messages) + 2] = {0}; /* parser does not check CRC */
	dc_iterator_t *iterator = NULL;
	dc_descriptor_t *descriptor = NULL;
	dc_parser_t *parser = NULL;
	dc_event_devinfo_t info = {0};
	dc_datetime_t datetime = {0};
	unsigned int count = 0;

	memcpy (data, header, sizeof(header));
	memcpy (data + sizeof(header), messages, sizeof(messages));

	check ("create descriptor iterator", dc_descriptor_iterator (&iterator) == DC_STATUS_SUCCESS);
	if (!iterator)
		return 1;
	while (dc_iterator_next (iterator, &descriptor) == DC_STATUS_SUCCESS) {
		if (dc_descriptor_get_type (descriptor) == DC_FAMILY_GARMIN)
			break;
		dc_descriptor_free (descriptor);
		descriptor = NULL;
	}
	dc_iterator_free (iterator);
	check ("Garmin descriptor", descriptor != NULL);
	if (!descriptor)
		return 1;

	check ("create parser", dc_parser_new2 (&parser, NULL, descriptor, data, sizeof(data)) == DC_STATUS_SUCCESS);
	dc_descriptor_free (descriptor);
	if (!parser)
		return 1;

	check ("device metadata", dc_parser_get_device_info (parser, &info) == DC_STATUS_SUCCESS &&
		info.model == 123 && info.firmware == 456);
	check ("parse samples", dc_parser_samples_foreach (parser, sample, &count) == DC_STATUS_SUCCESS);
	check ("sample count", count == 8);
	check ("ACTIVITY local offset", dc_parser_get_datetime (parser, &datetime) == DC_STATUS_SUCCESS &&
		datetime.timezone == (int) OFFSET);
	dc_parser_destroy (parser);
	return failures != 0;
}
