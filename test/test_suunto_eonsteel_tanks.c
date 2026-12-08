// AI-generated (Claude)
/*
 * Synthetic Suunto EON Steel/Core dive file: no device logs or identifying data.
 *
 * Checks the tank fields of the EON Steel parser. The dive header holds one
 * "Gases" group per gas (Gas.State, Gas.Oxygen, Gas.TankSize and
 * Gas.TankFillPressure). Every gas has a tank, so DC_FIELD_TANK_COUNT must
 * match DC_FIELD_GASMIX_COUNT. A tank with a fill pressure and a fractional
 * size is an imperial tank.
 *
 * See https://github.com/subsurface/subsurface/issues/5170
 */
#include <math.h>
#include <stdio.h>
#include <string.h>

#include <libdivecomputer/descriptor.h>
#include <libdivecomputer/iterator.h>
#include <libdivecomputer/parser.h>

/* Type ids of the descriptors in the synthetic dive file. */
#define T_STATE    1
#define T_OXYGEN   2
#define T_SIZE     3
#define T_PRESSURE 4

typedef struct blob_t {
	unsigned char data[1024];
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

/* Append a record holding a little-endian 32-bit float. */
static void
put_float (blob_t *blob, unsigned int type, float value)
{
	unsigned int bits = 0;
	unsigned char le[4];

	memcpy (&bits, &value, sizeof (value));
	le[0] = bits & 0xFF;
	le[1] = (bits >> 8) & 0xFF;
	le[2] = (bits >> 16) & 0xFF;
	le[3] = (bits >> 24) & 0xFF;
	put_record (blob, type, le, sizeof (le));
}

/* Append the header data of one gas. */
static void
put_gas (blob_t *blob, unsigned char state, unsigned char oxygen, float size, float pressure)
{
	put_record (blob, T_STATE, &state, 1);
	put_record (blob, T_OXYGEN, &oxygen, 1);
	put_float (blob, T_SIZE, size);
	put_float (blob, T_PRESSURE, pressure);
}

/*
 * Build a dive file the way suunto_eonsteel_device_foreach() hands it to
 * the parser: the 4-byte time from the file name, "SBEM" and four NUL
 * bytes, then the descriptors and the header data of two gases.
 */
static void
build_dive (blob_t *blob)
{
	static const unsigned char head[12] = {0, 0, 0, 0, 'S', 'B', 'E', 'M', 0, 0, 0, 0};

	blob->size = 0;
	put (blob, head, sizeof (head));
	put_descriptor (blob, T_STATE,
		"<PTH>sml.DeviceLog.Header.Diving.Gases+Gas.State\n"
		"<FRM>enum:0=Off,1=Primary,3=Diluent,4=Oxygen");
	put_descriptor (blob, T_OXYGEN,
		"<PTH>sml.DeviceLog.Header.Diving.Gases.Gas.Oxygen\n"
		"<FRM>uint8,precision=2");
	put_descriptor (blob, T_SIZE,
		"<PTH>sml.DeviceLog.Header.Diving.Gases.Gas.TankSize\n"
		"<FRM>float32,precision=5");
	put_descriptor (blob, T_PRESSURE,
		"<PTH>sml.DeviceLog.Header.Diving.Gases.Gas.TankFillPressure\n"
		"<FRM>float32,precision=0");

	/* Metric tank: 15 l at 200 bar, nitrox 32. */
	put_gas (blob, 1, 32, 15.0f, 200.0f);
	/* Imperial tank: AL80, 11.1 l at 206.8 bar (3000 psi), air. */
	put_gas (blob, 1, 21, 11.1f, 206.8f);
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

/* Check one tank against the expected values. */
static void
check_tank (dc_parser_t *parser, unsigned int idx, double volume, double workpressure, unsigned int type)
{
	char name[64];
	dc_tank_t tank;

	memset (&tank, 0, sizeof (tank));
	snprintf (name, sizeof (name), "tank %u", idx);
	check (name, dc_parser_get_field (parser, DC_FIELD_TANK, idx, &tank) == DC_STATUS_SUCCESS);
	snprintf (name, sizeof (name), "tank %u gas mix", idx);
	check (name, tank.gasmix == idx);
	snprintf (name, sizeof (name), "tank %u volume", idx);
	check (name, fabs (tank.volume - volume) < 0.001);
	snprintf (name, sizeof (name), "tank %u work pressure", idx);
	check (name, fabs (tank.workpressure - workpressure) < 0.01);
	snprintf (name, sizeof (name), "tank %u metric/imperial", idx);
	check (name, (tank.type & (DC_TANKINFO_METRIC | DC_TANKINFO_IMPERIAL)) == type);
}

int
main (void)
{
	blob_t blob;
	dc_descriptor_t *descriptor = eoncore_descriptor ();
	dc_parser_t *parser = NULL;
	unsigned int ngases = 0, ntanks = 0;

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

	check ("gas mix count", dc_parser_get_field (parser, DC_FIELD_GASMIX_COUNT, 0, &ngases) == DC_STATUS_SUCCESS && ngases == 2);
	check ("tank count", dc_parser_get_field (parser, DC_FIELD_TANK_COUNT, 0, &ntanks) == DC_STATUS_SUCCESS && ntanks == ngases);

	check_tank (parser, 0, 15.0, 200.0, DC_TANKINFO_METRIC);
	check_tank (parser, 1, 11.1, 206.8, DC_TANKINFO_IMPERIAL);

	check ("destroy parser", dc_parser_destroy (parser) == DC_STATUS_SUCCESS);
	dc_descriptor_free (descriptor);

	return failures != 0;
}
