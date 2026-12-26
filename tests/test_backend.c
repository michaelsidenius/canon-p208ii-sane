/* test_backend.c - tests of the whole driver against the scanner in fake_scanner.c.
 *
 * Copyright (C) 2026 Michael Sidenius
 * SPDX-License-Identifier: GPL-2.0-or-later WITH SANE-exception
 *
 * Usage: test_backend <empty folder for configuration files>
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* the driver exports its functions under these names */
#define sane_init sane_canon_dr_init
#define sane_exit sane_canon_dr_exit
#define sane_get_devices sane_canon_dr_get_devices
#define sane_open sane_canon_dr_open
#define sane_close sane_canon_dr_close
#define sane_get_option_descriptor sane_canon_dr_get_option_descriptor
#define sane_control_option sane_canon_dr_control_option
#define sane_get_parameters sane_canon_dr_get_parameters
#define sane_start sane_canon_dr_start
#define sane_read sane_canon_dr_read
#define sane_cancel sane_canon_dr_cancel
#include "sane/sane.h"
#include "sane/saneopts.h"

#include "check.h"
#include "fake_scanner.h"

#define PAPER 1.10          /* white paper reflects more than the white target */

static const char *folder;

struct image
{
  SANE_Parameters size;
  unsigned char *data;
};

/* Both sides are 60 mm wide paper in the middle; outside it the target shows. A dark
 * bar of 5 mm marks the upper left corner of each side: 10 mm long on the front,
 * 20 mm on the back. A pale red bar tests small differences. */
static double
test_page (int side, double x, double y, int colour)
{
  double left = 78;

  if (x < left || x >= left + 60)
    return 1;
  if (y < 5 && x >= left + 5 && x < left + 5 + (side ? 20 : 10))
    return 0.1;
  if (y >= 10 && x >= left + 30 && x < left + 50)
    return colour == 0 ? PAPER : PAPER * 0.96;
  return PAPER;
}

static void
configure (const char *options)
{
  char path[4096];
  FILE *f;

  snprintf (path, sizeof (path), "%s/canon_dr.conf", folder);
  f = fopen (path, "w");
  if (!f)
    exit (2);
  fprintf (f, "%susb 0x1083 0x165f\n", options);
  fclose (f);
}

static const SANE_Option_Descriptor *
find_option (SANE_Handle h, const char *name, SANE_Int *number)
{
  const SANE_Option_Descriptor *d;
  SANE_Int i;

  for (i = 1; (d = sane_get_option_descriptor (h, i)); i++)
    if (d->name && !strcmp (d->name, name)) {
      *number = i;
      return d;
    }
  return NULL;
}

static SANE_Status
set_option (SANE_Handle h, const char *name, const void *value)
{
  char copy[128];
  SANE_Int number;
  const SANE_Option_Descriptor *d = find_option (h, name, &number);

  if (!d)
    return SANE_STATUS_UNSUPPORTED;
  memset (copy, 0, sizeof (copy));
  if (d->type == SANE_TYPE_STRING)
    strncpy (copy, value, sizeof (copy) - 1);
  else
    memcpy (copy, value, sizeof (SANE_Word));
  return sane_control_option (h, number, SANE_ACTION_SET_VALUE, copy, NULL);
}

/* Opens the scanner for duplex scans of 15 mm. */
static SANE_Handle
open_scanner (const char *mode, SANE_Int dpi)
{
  const SANE_Device **list;
  SANE_Handle h = NULL;
  SANE_Int version;
  SANE_Fixed length = SANE_FIX (15.0);

  CHECK (sane_init (&version, NULL) == SANE_STATUS_GOOD);
  CHECK (sane_get_devices (&list, SANE_TRUE) == SANE_STATUS_GOOD);
  if (!list || !list[0])
    return NULL;
  CHECK (!strcmp (list[0]->model, "P-208II"));
  if (sane_open (list[0]->name, &h) != SANE_STATUS_GOOD)
    return NULL;
  CHECK (set_option (h, SANE_NAME_SCAN_SOURCE, "ADF Duplex") == SANE_STATUS_GOOD);
  CHECK (set_option (h, SANE_NAME_SCAN_MODE, mode) == SANE_STATUS_GOOD);
  CHECK (set_option (h, SANE_NAME_SCAN_RESOLUTION, &dpi) == SANE_STATUS_GOOD);
  CHECK (set_option (h, SANE_NAME_SCAN_BR_Y, &length) == SANE_STATUS_GOOD);
  return h;
}

static void
close_scanner (SANE_Handle h)
{
  if (h)
    sane_close (h);
  sane_exit ();
}

static SANE_Status
scan_side (SANE_Handle h, struct image *image)
{
  SANE_Status status = sane_start (h);
  size_t size, used = 0;
  SANE_Int got;

  memset (image, 0, sizeof (*image));
  if (status != SANE_STATUS_GOOD)
    return status;
  CHECK (sane_get_parameters (h, &image->size) == SANE_STATUS_GOOD);
  size = (size_t) image->size.bytes_per_line * (size_t) image->size.lines;
  image->data = calloc (1, size);
  while ((status = sane_read (h, image->data + used, (SANE_Int) (size - used), &got))
    == SANE_STATUS_GOOD) {
    used += (size_t) got;
    if (used == size) {
      unsigned char extra;
      status = sane_read (h, &extra, 1, &got);
      break;
    }
  }
  CHECK (status != SANE_STATUS_EOF || used == size);
  return status == SANE_STATUS_EOF ? SANE_STATUS_GOOD : status;
}

/* Average of a rectangle given in mm. */
static double
tone (const struct image *image, double x, double y, double w, double h, int colour)
{
  double scale = image->size.pixels_per_line / 215.4, sum = 0;
  int colours = image->size.format == SANE_FRAME_RGB ? 3 : 1;
  int row, column, count = 0;

  for (row = (int) (y * scale); row < (y + h) * scale; row++)
    for (column = (int) (x * scale); column < (x + w) * scale; column++, count++)
      sum += image->data[row * image->size.bytes_per_line + column * colours + colour];
  return sum / count;
}

static void
check_page (const struct image *image, int side, double white)
{
  int colours = image->size.format == SANE_FRAME_RGB ? 3 : 1;
  int colour;
  double bar = side ? 20 : 10;

  for (colour = 0; colour < colours; colour++) {
    CHECK_NEAR (tone (image, 10, 1, 50, 12, colour), white, 1.5);     /* target */
    CHECK_NEAR (tone (image, 80, 6, 25, 3, colour), white * PAPER, 1.5);
    CHECK_NEAR (tone (image, 84, 1, bar - 2, 3, colour), white * 0.1, 1.5);
    CHECK_NEAR (tone (image, 84 + bar, 1, 10, 3, colour), white * PAPER, 1.5);
    if (colours == 3)
      CHECK_NEAR (tone (image, 110, 11, 15, 3, colour),
        white * PAPER * (colour ? 0.96 : 1), 1.5);
  }
}

/* Largest difference between columns of even paper: stripes along the page. */
static double
stripes (const struct image *image)
{
  double low = 999, high = 0, x;

  for (x = 80; x < 105; x += 0.5) {
    double t = tone (image, x, 6, 0.3, 8, 0);
    if (t < low) low = t;
    if (t > high) high = t;
  }
  return high - low;
}

static void
test_duplex (const char *mode, SANE_Int dpi)
{
  SANE_Handle h;
  struct image image;
  int side, sheet, scans = 0;

  fake_reset ();
  fake.page = test_page;
  fake.sheets = 2;
  configure ("option p208-white 200\n");
  h = open_scanner (mode, dpi);
  CHECK (h != NULL);
  for (sheet = 0; h && sheet < 2; sheet++)
    for (side = 0; side < 2; side++) {
      CHECK (scan_side (h, &image) == SANE_STATUS_GOOD);
      if (!image.data)
        break;
      check_page (&image, side, 200);
      CHECK (stripes (&image) < 2.5);
      free (image.data);
      /* calibrated once, not for every page */
      if (!sheet && !side)
        scans = fake.calibration_scans;
      CHECK (fake.calibration_scans == scans);
    }
  CHECK (sane_start (h) == SANE_STATUS_NO_DOCS);
  CHECK (fake.page_scans == 2);
  CHECK (fake.rejected == 0);
  CHECK (fake.calibration_scans <= 12);
  close_scanner (h);
}

static void
test_change_of_resolution (void)
{
  SANE_Handle h;
  struct image image;
  SANE_Int dpi = 600;
  int scans;

  fake_reset ();
  fake.page = test_page;
  fake.sheets = 2;
  configure ("option p208-white 200\n");
  h = open_scanner ("Color", 300);
  CHECK (scan_side (h, &image) == SANE_STATUS_GOOD);
  free (image.data);
  sane_cancel (h);
  scans = fake.calibration_scans;
  CHECK (set_option (h, SANE_NAME_SCAN_RESOLUTION, &dpi) == SANE_STATUS_GOOD);
  CHECK (scan_side (h, &image) == SANE_STATUS_GOOD);
  CHECK (fake.calibration_scans > scans);
  if (image.data)
    check_page (&image, 0, 200);
  free (image.data);
  close_scanner (h);
}

/* Settings that lock a real P-208II must not be offered. */
static void
test_options (void)
{
  SANE_Handle h;
  const SANE_Option_Descriptor *d;
  SANE_Int number, i;

  fake_reset ();
  configure ("");
  h = open_scanner ("Gray", 300);
  d = find_option (h, SANE_NAME_SCAN_RESOLUTION, &number);
  CHECK (d && d->constraint_type == SANE_CONSTRAINT_WORD_LIST);
  for (i = 1; d && i <= d->constraint.word_list[0]; i++)
    CHECK (d->constraint.word_list[i] != 400);
  d = find_option (h, "dropout-front", &number);
  CHECK (d && !SANE_OPTION_IS_ACTIVE (d->cap));
  d = find_option (h, "dropout-back", &number);
  CHECK (d && !SANE_OPTION_IS_ACTIVE (d->cap));
  CHECK (fake.rejected == 0);         /* was not asked about an imprinter */
  close_scanner (h);
}

static double
white_level (const char *options)
{
  SANE_Handle h;
  struct image image;
  double level = -1;

  fake_reset ();
  fake.page = test_page;
  fake.sheets = 1;
  configure (options);
  h = open_scanner ("Color", 300);
  if (h && scan_side (h, &image) == SANE_STATUS_GOOD)
    level = tone (&image, 10, 1, 50, 12, 1);
  if (h && image.data)
    free (image.data);
  close_scanner (h);
  return level;
}

static void
test_configuration (void)
{
  CHECK_NEAR (white_level (""), 190, 1.5);
  CHECK_NEAR (white_level ("option p208-white 150\n"), 150, 1.5);
  CHECK_NEAR (white_level ("option p208-white 150 # comment\n"), 150, 1.5);
  CHECK_NEAR (white_level ("option p208-gain 40\noption p208-target 180\n"), 190, 1.5);
  /* mistakes are ignored, the rest counts */
  CHECK_NEAR (white_level ("option p208-white 999\n"), 190, 1.5);
  CHECK_NEAR (white_level ("option p208-white\n"), 190, 1.5);
  CHECK_NEAR (white_level ("option p208-white 150 151\n"), 190, 1.5);
  CHECK_NEAR (white_level ("option p208-nothing 5\noption p208-white 150\n"), 150, 1.5);
  CHECK_NEAR (white_level ("option p208-a-name-that-is-much-longer-than-the-buffer 5\n"), 190, 1.5);
}

static void
test_problems (void)
{
  SANE_Handle h;
  struct image image;
  int after;

  /* unplugged at every stage of a scan: an error, no crash and no endless loop */
  for (after = 0; after < 200; after += 3) {
    fake_reset ();
    fake.page = test_page;
    fake.sheets = 1;
    configure ("");
    h = open_scanner ("Color", 300);
    if (!h)
      continue;
    fake.fail_after = after;
    if (scan_side (h, &image) == SANE_STATUS_GOOD) {
      free (image.data);
      close_scanner (h);
      break;                          /* got through: later is no different */
    }
    free (image.data);
    close_scanner (h);
  }
  CHECK (after > 30);

  /* the lamp is broken */
  fake_reset ();
  fake.page = test_page;
  fake.sheets = 1;
  fake.sensor[0].lamp_works = 0;
  configure ("");
  h = open_scanner ("Color", 300);
  CHECK (h && sane_start (h) == SANE_STATUS_IO_ERROR);
  close_scanner (h);

  /* paper shorter than the scan: the rest is filled up */
  fake_reset ();
  fake.page = test_page;
  fake.sheets = 1;
  fake.paper_mm = 8;
  configure ("");
  h = open_scanner ("Color", 300);
  CHECK (h && scan_side (h, &image) == SANE_STATUS_GOOD);
  free (image.data);
  close_scanner (h);
}

int
main (int argc, char **argv)
{
  if (argc != 2)
    return 2;
  folder = argv[1];
  setenv ("SANE_CONFIG_DIR", folder, 1);
  test_options ();
  test_duplex ("Color", 300);
  test_duplex ("Color", 600);
  test_duplex ("Gray", 300);
  test_change_of_resolution ();
  test_configuration ();
  test_problems ();
  return check_summary ("backend");
}
