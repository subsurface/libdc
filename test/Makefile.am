AUTOMAKE_OPTIONS = subdir-objects

AM_CPPFLAGS = -I$(top_builddir)/include -I$(top_srcdir)/include
LDADD = $(top_builddir)/src/libdivecomputer.la

check_PROGRAMS = test_descriptor_product_name test_mares_iconhd_freedive test_halcyon_symbios_gases test_shearwater_tank_battery test_suunto_eonsteel_tanks test_suunto_eonsteel_ventilation test_suunto_eonsteel_bounds test_suunto_eonsteel_field_sizes test_suunto_eonsteel_deco

test_descriptor_product_name_SOURCES = test_descriptor_product_name.c
test_mares_iconhd_freedive_SOURCES = test_mares_iconhd_freedive.c $(top_srcdir)/src/array.c
test_mares_iconhd_freedive_CPPFLAGS = $(AM_CPPFLAGS) -I$(top_srcdir)/src
test_halcyon_symbios_gases_SOURCES = test_halcyon_symbios_gases.c
test_shearwater_tank_battery_SOURCES = test_shearwater_tank_battery.c
test_suunto_eonsteel_tanks_SOURCES = test_suunto_eonsteel_tanks.c
test_suunto_eonsteel_ventilation_SOURCES = test_suunto_eonsteel_ventilation.c
test_suunto_eonsteel_bounds_SOURCES = test_suunto_eonsteel_bounds.c
test_suunto_eonsteel_field_sizes_SOURCES = test_suunto_eonsteel_field_sizes.c
test_suunto_eonsteel_deco_SOURCES = test_suunto_eonsteel_deco.c

TESTS = test_descriptor_product_name test_mares_iconhd_freedive test_halcyon_symbios_gases test_shearwater_tank_battery test_suunto_eonsteel_tanks test_suunto_eonsteel_ventilation test_suunto_eonsteel_bounds test_suunto_eonsteel_field_sizes test_suunto_eonsteel_deco

EXTRA_DIST = \
	run-parse.sh \
	fixtures/manifest.txt \
	fixtures/shearwater_petrel2-0001.bin \
	fixtures/hw_ostc5-0001.bin \
	fixtures/garmin_descent_mk1-0001.bin
