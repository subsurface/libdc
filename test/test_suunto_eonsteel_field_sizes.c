// AI-generated (Claude)
/*
 * Synthetic, malformed Suunto EON Steel/Core dive files: no device logs or
 * identifying data.
 *
 * Checks that the EON Steel parser decodes each header value only from the
 * bytes of its own record. Every fixed-size value gets a record that is one
 * byte shorter than its type, and every utf8 value a record without a NUL
 * byte. In one dive file the record is followed by another one with the
 * type id 'R' (0x52), so a decoder that reads past its record picks up
 * known bytes: it then reports a value where there must be none, or a
 * longer string. In a second dive file the record is the last one, where
 * only the sanitizer build catches a read past it.
 *
 * See https://github.com/subsurface/libdc/pull/158
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <libdivecomputer/descriptor.h>
#include <libdivecomputer/iterator.h>
#include <libdivecomputer/parser.h>

/* Type ids of the descriptors in the synthetic dive files. */
#define T_RECORD   1	/* the record under test */
#define T_STATE    2	/* gas state, before a tank fill pressure or a gas */
#define T_TANKSIZE 3	/* tank size, before a tank fill pressure */
#define T_SETPOINT 4	/* setpoint sample, after a setpoint */
#define T_OXYGEN   5	/* oxygen of the gas before an empty gas state */
#define T_NEXT     'R'	/* the record after the one under test */

#define STATE_DESC \
	"<PTH>sml.DeviceLog.Header.Diving.Gases+Gas.State\n" \
	"<FRM>enum:0=Off,1=Primary,3=Diluent,4=Oxygen"
#define TANKSIZE_DESC \
	"<PTH>sml.DeviceLog.Header.Diving.Gases.Gas.TankSize\n" \
	"<FRM>float32,precision=5"
#define OXYGEN_DESC \
	"<PTH>sml.DeviceLog.Header.Diving.Gases.Gas.Oxygen\n" \
	"<FRM>uint8,precision=2"
#define SETPOINT_DESC \
	"<PTH>sml.DeviceLog.Samples.Sample.Events.SetPoint.Type\n" \
	"<FRM>enum:0=Low,1=High,2=Custom"
#define NEXT_DESC \
	"<PTH>sml.DeviceLog.Header.Activity\n" \
	"<FRM>utf8"

/* What a case checks after parsing. */
typedef enum probe_t {
	STRING,		/* the string field `key` is `expected`, or there is none */
	FIELD,		/* there is no field `field` */
	WORKPRESSURE,	/* tank 1 has no working pressure */
	SETPOINT,	/* the setpoint sample of type `field` reports 0 bar */
	GASSTATE,	/* a second gas without a type, the first one unchanged */
} probe_t;

typedef struct header_case_t {
	const char *path;	/* the descriptor path after "sml.DeviceLog." */
	const char *format;
	const char *value;	/* the record, or NULL for zero bytes */
	unsigned int size;	/* the size of the record */
	probe_t probe;
	const char *key;
	const char *expected;
	unsigned int field;
} header_case_t;

/* A utf8 value longer than the 255 bytes of dc_field_add_string_fmt(). */
#define LONG_SIZE 300
static char long_value[LONG_SIZE + 1];

static const header_case_t header_cases[] = {
	/* utf8 values without a NUL byte: only the bytes of the record count. */
	{"Device.SerialNumber", "utf8", "ABC", 3, STRING, "Serial", "ABC", 0},
	{"Device.Info.HW", "utf8", "ABC", 3, STRING, "HW Version", "ABC", 0},
	{"Device.Info.SW", "utf8", "ABC", 3, STRING, STRING_KEY_FIRMWARE_VERSION, "ABC", 0},
	{"Device.Info.BatteryAtStart", "utf8", "ABC", 3, STRING, "Battery at start", "ABC", 0},
	{"Device.Info.BatteryAtEnd", "utf8", "ABC", 3, STRING, "Battery at end", "ABC", 0},
	{"Header.Diving.Gases.Gas.TransmitterID", "utf8", "ABC", 3, STRING, "Transmitter ID", "ABC", 0},
	{"Header.Diving.Algorithm", "utf8", "ABC", 3, STRING, "Deco algorithm", "ABC", 0},
	{"Header.Diving.DiveMode", "utf8", "ABC", 3, STRING, "Dive Mode", "ABC", 0},
	{"Header.DateTime", "utf8", "ABC", 3, STRING, "Dive ID", "ABC", 0},
	{"Device.SerialNumber", "utf8", long_value, LONG_SIZE, STRING, "Serial", long_value, 0},
	/* "CC" and the type id of the next record must not make a CCR dive. */
	{"Header.Diving.DiveMode", "utf8", "CC", 2, FIELD, NULL, NULL, DC_FIELD_DIVEMODE},

	/* Fixed-size values one byte short: there must be no value. */
	{"Header.Depth.Max", "float32,precision=2", NULL, 3, FIELD, NULL, NULL, DC_FIELD_MAXDEPTH},
	{"Header.Diving.SurfacePressure", "uint32", NULL, 3, FIELD, NULL, NULL, DC_FIELD_ATMOSPHERIC},
	/*
	 * An empty state still starts a gas. Its type is unknown: the type id
	 * of the next record, 'R' (82), is a valid state here, so that reading
	 * it would show.
	 */
	{"Header.Diving.Gases+Gas.State", "enum:0=Off,1=Primary,3=Diluent,4=Oxygen,82=Oxygen", NULL, 0, GASSTATE, NULL, NULL, 0},
	{"Header.Diving.Gases.Gas.Oxygen", "uint8,precision=2", NULL, 0, FIELD, NULL, NULL, DC_FIELD_GASMIX},
	{"Header.Diving.Gases.Gas.Helium", "uint8,precision=2", NULL, 0, FIELD, NULL, NULL, DC_FIELD_GASMIX},
	{"Header.Diving.Gases.Gas.TankSize", "float32,precision=5", NULL, 3, FIELD, NULL, NULL, DC_FIELD_TANK},
	{"Header.Diving.Gases.Gas.TankFillPressure", "float32,precision=0", NULL, 3, WORKPRESSURE, NULL, NULL, 0},
	{"Header.Diving.Gases.Gas.TransmitterStartBatteryCharge", "int8,precision=2", NULL, 0, STRING, "Transmitter Battery at start", NULL, 0},
	{"Header.Diving.Gases.Gas.TransmitterEndBatteryCharge", "int8,precision=2", NULL, 0, STRING, "Transmitter Battery at end", NULL, 0},
	{"Header.Diving.Conservatism", "int8", NULL, 0, STRING, "Personal Adjustment", NULL, 0},
	{"Header.Diving.LowSetPoint", "uint32", NULL, 3, SETPOINT, NULL, NULL, 0},
	{"Header.Diving.HighSetPoint", "uint32", NULL, 3, SETPOINT, NULL, NULL, 1},
	{"Header.Diving.DesaturationTime", "uint32", NULL, 3, STRING, "Desaturation Time", NULL, 0},
	{"Header.Diving.SurfaceTime", "uint32", NULL, 3, STRING, "Surface Time", NULL, 0},
	{"Header.Ventilation.Avg", "uint16,precision=6", NULL, 1, STRING, "Average gas consumption [L/min]", NULL, 0},
};

typedef struct blob_t {
	unsigned char data[1024];
	unsigned int size;
} blob_t;

/* The setpoint samples of one dive. */
typedef struct setpoints_t {
	unsigned int count;
	double value;
} setpoints_t;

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

/* Append a data record with the length as 0xFF and a 32-bit length. */
static void
put_record_ff (blob_t *blob, unsigned int type, const void *value, unsigned int size)
{
	unsigned char head[6] = {(unsigned char) type, 0xFF,
		size & 0xFF, (size >> 8) & 0xFF, (size >> 16) & 0xFF, (size >> 24) & 0xFF};

	put (blob, head, sizeof (head));
	put (blob, value, size);
}

/*
 * Build the dive file of a header case: the descriptors, the records the
 * case needs before the one under test, the record under test, and the
 * next record unless the record under test is to be the last one.
 */
static void
build_header_dive (blob_t *blob, const header_case_t *c, int last)
{
	static const unsigned char zeros[4] = {0, 0, 0, 0};
	static const unsigned char primary = 1;
	static const unsigned char oxygen = 21;
	static const unsigned char tanksize[4] = {0x00, 0x00, 0x40, 0x41}; /* 12.0f */
	static const char next[] = "Diving";
	unsigned char setpoint = (unsigned char) c->field;
	char text[160];

	put_head (blob);
	snprintf (text, sizeof (text), "<PTH>sml.DeviceLog.%s\n<FRM>%s", c->path, c->format);
	put_descriptor (blob, T_RECORD, text);
	put_descriptor (blob, T_NEXT, NEXT_DESC);

	if (c->probe == WORKPRESSURE) {
		put_descriptor (blob, T_STATE, STATE_DESC);
		put_descriptor (blob, T_TANKSIZE, TANKSIZE_DESC);
		put_record (blob, T_STATE, &primary, 1);
		put_record (blob, T_TANKSIZE, tanksize, sizeof (tanksize));
	}
	if (c->probe == GASSTATE) {
		put_descriptor (blob, T_STATE, STATE_DESC);
		put_descriptor (blob, T_OXYGEN, OXYGEN_DESC);
		put_record (blob, T_STATE, &primary, 1);
		put_record (blob, T_OXYGEN, &oxygen, 1);
	}
	if (c->probe == SETPOINT) {
		/* Samples are parsed after all header fields. */
		put_descriptor (blob, T_SETPOINT, SETPOINT_DESC);
		put_record (blob, T_SETPOINT, &setpoint, 1);
	}

	if (c->size >= 0xFF)
		put_record_ff (blob, T_RECORD, c->value, c->size);
	else
		put_record (blob, T_RECORD, c->value ? (const void *) c->value : (const void *) zeros, c->size);
	if (!last)
		put_record (blob, T_NEXT, next, sizeof (next));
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
 * Look up a string field. Returns the number of fields with that name and
 * copies the value of the last one.
 */
static int
get_string (dc_parser_t *parser, const char *key, char *value, size_t size)
{
	dc_field_string_t str;
	unsigned int idx;
	int found = 0;

	for (idx = 0; ; idx++) {
		memset (&str, 0, sizeof (str));
		if (dc_parser_get_field (parser, DC_FIELD_STRING, idx, &str) != DC_STATUS_SUCCESS)
			break;
		if (str.desc && str.value && strcmp (str.desc, key) == 0) {
			found++;
			snprintf (value, size, "%s", str.value);
		}
		free ((void *) str.value);
	}

	return found;
}

static void
setpoint_cb (dc_sample_type_t type, const dc_sample_value_t *value, void *userdata)
{
	setpoints_t *setpoints = (setpoints_t *) userdata;

	if (type == DC_SAMPLE_SETPOINT) {
		setpoints->count++;
		setpoints->value = value->setpoint;
	}
}

/* Parse the dive file of a header case and check what the case probes. */
static void
check_header_case (dc_descriptor_t *descriptor, const header_case_t *c, int last)
{
	char label[160], name[320];
	char value[512] = "";
	/* The output of each field type a case checks, typed and aligned. */
	union {
		double number;
		dc_divemode_t divemode;
		dc_gasmix_t gasmix;
		dc_tank_t tank;
	} field;
	dc_parser_t *parser = NULL;
	dc_tank_t tank;
	dc_gasmix_t gasmix;
	unsigned int gases = 0;
	setpoints_t setpoints = {0, 0.0};
	blob_t blob;
	int found;

	snprintf (label, sizeof (label), "%s, size %u%s", c->path, c->size, last ? ", last record" : "");
	build_header_dive (&blob, c, last);

	snprintf (name, sizeof (name), "%s: create parser", label);
	check (name, dc_parser_new2 (&parser, NULL, descriptor, blob.data, blob.size) == DC_STATUS_SUCCESS);
	if (parser == NULL)
		return;

	switch (c->probe) {
	case STRING:
		found = get_string (parser, c->key, value, sizeof (value));
		if (c->expected) {
			snprintf (name, sizeof (name), "%s: %s \"%s\", expected \"%s\"", label, c->key,
				found ? value : "(no field)", c->expected);
			check (name, found == 1 && strcmp (value, c->expected) == 0);
		} else {
			snprintf (name, sizeof (name), "%s: %s \"%s\", expected no field", label, c->key, value);
			check (name, found == 0);
		}
		break;
	case FIELD:
		snprintf (name, sizeof (name), "%s: field %u present, expected none", label, c->field);
		check (name, dc_parser_get_field (parser, (dc_field_type_t) c->field, 0, &field) == DC_STATUS_UNSUPPORTED);
		break;
	case WORKPRESSURE:
		memset (&tank, 0, sizeof (tank));
		snprintf (name, sizeof (name), "%s: tank 1", label);
		check (name, dc_parser_get_field (parser, DC_FIELD_TANK, 0, &tank) == DC_STATUS_SUCCESS);
		snprintf (name, sizeof (name), "%s: working pressure %.3f bar, expected none", label, tank.workpressure);
		check (name, tank.workpressure == 0.0);
		break;
	case SETPOINT:
		dc_parser_samples_foreach (parser, setpoint_cb, &setpoints);
		snprintf (name, sizeof (name), "%s: %u setpoint samples, expected 1", label, setpoints.count);
		check (name, setpoints.count == 1);
		snprintf (name, sizeof (name), "%s: setpoint %.3f bar, expected 0", label, setpoints.value);
		check (name, setpoints.value == 0.0);
		break;
	case GASSTATE:
		dc_parser_get_field (parser, DC_FIELD_GASMIX_COUNT, 0, &gases);
		snprintf (name, sizeof (name), "%s: %u gases, expected 2", label, gases);
		check (name, gases == 2);
		memset (&gasmix, 0, sizeof (gasmix));
		dc_parser_get_field (parser, DC_FIELD_GASMIX, 0, &gasmix);
		snprintf (name, sizeof (name), "%s: gas 1 oxygen %.3f, expected 0.210", label, gasmix.oxygen);
		check (name, gasmix.oxygen > 0.2095 && gasmix.oxygen < 0.2105);
		memset (&gasmix, 0, sizeof (gasmix));
		dc_parser_get_field (parser, DC_FIELD_GASMIX, 1, &gasmix);
		snprintf (name, sizeof (name), "%s: gas 2 usage %d, expected none", label, (int) gasmix.usage);
		check (name, gasmix.usage == DC_USAGE_NONE);
		break;
	}

	snprintf (name, sizeof (name), "%s: destroy parser", label);
	check (name, dc_parser_destroy (parser) == DC_STATUS_SUCCESS);
}

int
main (void)
{
	dc_descriptor_t *descriptor = eoncore_descriptor ();
	size_t i;

	if (descriptor == NULL) {
		fprintf (stderr, "FAIL: no EON Core descriptor\n");
		return 1;
	}
	memset (long_value, 'A', LONG_SIZE);

	for (i = 0; i < sizeof (header_cases) / sizeof (header_cases[0]); i++) {
		check_header_case (descriptor, &header_cases[i], 0);
		check_header_case (descriptor, &header_cases[i], 1);
	}

	dc_descriptor_free (descriptor);

	return failures != 0;
}
