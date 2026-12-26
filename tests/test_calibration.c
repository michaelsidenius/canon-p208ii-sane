/* test_calibration.c - tests of src/canon_dr-p208.c against a simulated sensor.
 *
 * Copyright (C) 2026 Michael Sidenius
 * SPDX-License-Identifier: GPL-2.0-or-later WITH SANE-exception
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "canon_dr-p208.h"
#include "check.h"
#include "sensor.h"

#define CELLS (3 * 864)
#define LINES 8

struct bench
{
  struct sensor sensor[2];
  int stop_after;          /* measurements until the "scanner" fails; -1 = never */
  int measured;
  unsigned char data[LINES * CELLS];
};

static int
bench_measure (void *context, const struct p208_afe *afe, int lamp,
  struct p208_levels *levels)
{
  struct bench *b = context;
  int side, line, cell;

  if (b->stop_after >= 0 && b->measured >= b->stop_after)
    return 1;
  b->measured++;
  for (side = 0; side < 2; side++) {
    for (line = 0; line < LINES; line++)
      for (cell = 0; cell < CELLS; cell++)
        b->data[line * CELLS + cell] = (unsigned char) sensor_read (
          &b->sensor[side], afe->gain[side], afe->offset[side],
          afe->exposure[side][cell % 3], cell, lamp, 1);
    p208_read_levels (b->data, CELLS, CELLS, LINES, side, levels);
  }
  return 0;
}

static struct bench *
new_bench (void)
{
  struct bench *b = calloc (1, sizeof (*b));
  if (!b)
    exit (2);
  b->sensor[0] = b->sensor[1] = sensor_typical ();
  b->stop_after = -1;
  return b;
}

/* The calibration must do its job: target level reached in every colour, black
 * just above 0. */
static void
check_result (struct bench *b, const struct p208_afe *afe, int target)
{
  struct p208_levels levels;
  int side, channel;

  bench_measure (b, afe, 1, &levels);
  for (side = 0; side < 2; side++)
    for (channel = 0; channel < 3; channel++)
      CHECK_NEAR (levels.bright[side][channel], target, 5);
  bench_measure (b, afe, 0, &levels);
  for (side = 0; side < 2; side++)
    CHECK (levels.low[side] >= 1 && levels.low[side] <= 7);
}

static void
test_settings (void)
{
  struct p208_settings s, before;

  p208_default_settings (&s);
  CHECK (p208_set (&s, "white", 200) == 0 && s.white == 200);
  CHECK (p208_set (&s, "gain", 0) == 0 && s.gain == 0);
  CHECK (p208_set (&s, "gain", 63) == 0 && s.gain == 63);
  before = s;
  CHECK (p208_set (&s, "gain", 64) == -1);
  CHECK (p208_set (&s, "white", 256) == -1);
  CHECK (p208_set (&s, "white", -1) == -1);
  CHECK (p208_set (&s, "white", 4294967296L + 200) == -1);
  CHECK (p208_set (&s, "", 1) == -1);
  CHECK (p208_set (&s, "whit", 200) == -1);
  CHECK (memcmp (&s, &before, sizeof (s)) == 0);
}

static void
test_levels (void)
{
  unsigned char data[2 * 320];
  struct p208_levels levels;
  int i;

  /* red 100, green 150, blue 200; three dirty or defective cells are ignored,
   * and so are the padding bytes after 300 cells */
  for (i = 0; i < 640; i++)
    data[i] = i % 320 >= 300 ? 255 : 100 + 50 * (i % 320 % 3);
  data[0] = 0;
  data[7] = 255;
  data[320 + 11] = 255;
  p208_read_levels (data, 300, 320, 2, 1, &levels);
  CHECK (levels.low[1] == 100 && levels.high[1] == 200);
  CHECK (levels.bright[1][0] == 100 && levels.bright[1][1] == 150
    && levels.bright[1][2] == 200);

  memset (data, 255, sizeof (data));
  p208_read_levels (data, 300, 320, 2, 0, &levels);
  CHECK (levels.low[0] == 255 && levels.high[0] == 255);
  memset (data, 0, sizeof (data));
  p208_read_levels (data, 300, 320, 2, 0, &levels);
  CHECK (levels.low[0] == 0 && levels.high[0] == 0);
}

static void
test_tune_typical (void)
{
  struct bench *b = new_bench ();
  struct p208_settings s;
  struct p208_afe afe;
  int scans = 0;

  p208_default_settings (&s);
  CHECK (p208_tune (&s, 300, 0, bench_measure, b, &afe, &scans) == P208_OK);
  CHECK (scans == b->measured && scans <= 8);
  check_result (b, &afe, s.target);
  CHECK (p208_tune (&s, 600, 0, bench_measure, b, &afe, NULL) == P208_OK);
  check_result (b, &afe, s.target);

  /* less light for modes that light all colours at once */
  CHECK (p208_tune (&s, 300, 1, bench_measure, b, &afe, NULL) == P208_OK);
  check_result (b, &afe, s.target / 2);

  /* a chosen gain is kept */
  p208_set (&s, "gain", 40);
  CHECK (p208_tune (&s, 300, 0, bench_measure, b, &afe, NULL) == P208_OK);
  CHECK (afe.gain[0] == 40 && afe.gain[1] == 40);
  check_result (b, &afe, s.target);
  free (b);
}

/* 300 scanners that differ in brightness, colour balance, black level, noise. */
static void
test_tune_many (void)
{
  struct bench *b = new_bench ();
  struct p208_settings s;
  struct p208_afe afe;
  unsigned int seed = 7;
  int i, side, channel, scans;

  p208_default_settings (&s);
  for (i = 0; i < 300; i++) {
    for (side = 0; side < 2; side++) {
      struct sensor *sensor = &b->sensor[side];
      sensor->brightness = 0.6 + 1.2 * sensor_random (&seed);
      sensor->neutral = 118 + 20 * sensor_random (&seed);
      sensor->noise = 2 * sensor_random (&seed);
      sensor->cell_spread = 0.6 * sensor_random (&seed);
      for (channel = 0; channel < 3; channel++)
        sensor->balance[channel] = 0.8 + 0.4 * sensor_random (&seed);
    }
    CHECK (p208_tune (&s, i % 2 ? 300 : 600, 0, bench_measure, b, &afe,
      &scans) == P208_OK);
    CHECK (scans <= 16);
    check_result (b, &afe, s.target);
  }
  free (b);
}

static void
test_tune_problems (void)
{
  struct bench *b = new_bench ();
  struct p208_settings s;
  struct p208_afe afe;
  int i, scans;

  p208_default_settings (&s);

  /* scanner unplugged at any point */
  for (i = 0; i < 4; i++) {
    b->measured = 0;
    b->stop_after = i;
    CHECK (p208_tune (&s, 300, 0, bench_measure, b, &afe, &scans) == P208_STOPPED);
    CHECK (scans == i + 1);
  }
  b->stop_after = -1;

  /* one lamp broken */
  b->sensor[1].lamp_works = 0;
  CHECK (p208_tune (&s, 300, 0, bench_measure, b, &afe, NULL) == P208_NO_LIGHT);
  b->sensor[1].lamp_works = 1;

  /* a weak lamp: more gain on that side only */
  b->sensor[0].brightness = 0.35;
  CHECK (p208_tune (&s, 300, 0, bench_measure, b, &afe, NULL) == P208_OK);
  CHECK (afe.gain[0] > afe.gain[1]);
  check_result (b, &afe, s.target);

  /* but not if the user has chosen the gain: the most light allowed */
  p208_set (&s, "gain", 36);
  CHECK (p208_tune (&s, 300, 0, bench_measure, b, &afe, NULL) == P208_NOT_REACHED);
  CHECK (afe.gain[0] == 36 && afe.gain[1] == 36);
  for (i = 0; i < 3; i++)
    CHECK (afe.exposure[0][i] == s.max_exposure);
  p208_set (&s, "gain", 0);

  /* weaker than the scanner can make up for: as bright as possible */
  b->sensor[0].brightness = 0.1;
  CHECK (p208_tune (&s, 300, 0, bench_measure, b, &afe, &scans) == P208_NOT_REACHED);
  CHECK (afe.gain[0] == P208_GAIN_MAX && scans <= 40);

  /* far too bright: finds its way down */
  b->sensor[0].brightness = 6;
  CHECK (p208_tune (&s, 300, 0, bench_measure, b, &afe, NULL) == P208_OK);
  check_result (b, &afe, s.target);
  free (b);
}

/* After correction every cell must show the same paper equally bright. */
static void
test_table (void)
{
  static const double paper[] = { 0, 0.1, 0.5, 0.9, 1, 1.15 };
  struct sensor sensor = sensor_typical ();
  struct p208_table table;
  unsigned char line[CELLS], copy[CELLS];
  int i, cell, lamp;
  size_t p;

  memset (&table, 0, sizeof (table));
  sensor.noise = 0.4;
  CHECK (p208_table_init (&table, CELLS) == 0);
  for (lamp = 0; lamp < 2; lamp++)
    for (i = 0; i < 48; i++) {
      for (cell = 0; cell < CELLS; cell++)
        line[cell] = (unsigned char) sensor_read (&sensor, 55, 132, 1100, cell, lamp, 1);
      p208_table_add (&table, lamp, line);
    }

  /* not finished yet: lines pass unchanged */
  memcpy (copy, line, CELLS);
  p208_table_apply (&table, line);
  CHECK (memcmp (copy, line, CELLS) == 0);

  CHECK (p208_table_finish (&table, 200) == 0);
  CHECK (p208_table_noise (&table) > 5 && p208_table_noise (&table) < 100);
  for (p = 0; p < sizeof (paper) / sizeof (paper[0]); p++) {
    double sum = 0;
    for (cell = 0; cell < CELLS; cell++)
      line[cell] = (unsigned char) sensor_read (&sensor, 55, 132, 1100, cell, 1, paper[p]);
    p208_table_apply (&table, line);
    for (cell = 0; cell < CELLS; cell++) {
      /* rounding and noise count more in weak cells */
      CHECK_NEAR (line[cell], paper[p] * 200, 5);
      sum += line[cell];
    }
    CHECK_NEAR (sum / CELLS, paper[p] * 200, 1);
  }
  p208_table_free (&table);
  p208_table_free (&table);

  /* an empty table changes nothing */
  p208_table_apply (&table, line);
  CHECK (p208_table_finish (&table, 200) == -1);
  CHECK (p208_table_noise (&table) == 0);
  CHECK (p208_table_init (&table, 0) == -1);
}

/* Defective cells and extreme settings must not overflow. */
static void
test_table_limits (void)
{
  struct p208_table table;
  static const unsigned char dark[4] = { 0, 255, 10, 200 }, lit[4] = { 0, 255, 12, 100 };
  unsigned char line[4] = { 255, 255, 255, 255 };
  int i;

  memset (&table, 0, sizeof (table));
  CHECK (p208_table_init (&table, 4) == 0);
  for (i = 0; i < P208_FINE_LINES_MAX; i++)
    p208_table_add (&table, 0, dark);
  CHECK (p208_table_finish (&table, 255) == -1);    /* lamp on is missing */
  for (i = 0; i < P208_FINE_LINES_MAX; i++)
    p208_table_add (&table, 1, lit);
  CHECK (p208_table_finish (&table, P208_WHITE_MAX) == 0);
  p208_table_apply (&table, line);
  CHECK (line[0] == 255 && line[1] == 0 && line[2] == 255 && line[3] == 255);
  p208_table_free (&table);
}

int
main (void)
{
  test_settings ();
  test_levels ();
  test_tune_typical ();
  test_tune_many ();
  test_tune_problems ();
  test_table ();
  test_table_limits ();
  return check_summary ("calibration");
}
