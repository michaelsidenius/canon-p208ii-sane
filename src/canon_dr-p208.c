/* canon_dr-p208.c - light calibration for the Canon P-208 and P-208II.
 *
 * Copyright (C) 2026 Michael Sidenius
 * SPDX-License-Identifier: GPL-2.0-or-later WITH SANE-exception
 *
 * The interface and the reason for this module are described in canon_dr-p208.h.
 */
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "canon_dr-p208.h"

/* Black level the darkest cells should have: above 0, so that nothing is cut
 * off, and no higher than needed, since it uses up part of the scale. */
#define BLACK_LOW 2
#define BLACK_AIM 3
#define BLACK_HIGH 5
#define OFFSET_START 129        /* neutral point; lower values read as 0 */
#define OFFSET_MAX 255
#define OFFSET_CLIPPED_STEP 8   /* step when the level is 0: distance unknown */

#define LIGHT_TOLERANCE 3       /* accepted distance from the target level */
#define SATURATED 250           /* from here on a level says "at least" */
#define MIN_SIGNAL 10           /* lamp on minus lamp off below this: no light */
#define MAX_ROUNDS 8            /* for each of the two searches */
#define MAX_PASSES 3            /* both searches again, after raising the gain */

#define P208_SCALE 64           /* fractions kept in the fine tables */
#define MIN_CELL (16 * P208_SCALE) /* weakest cell that is still amplified */

/* Starting points. A low gain with much light gives the least noise (measured:
 * docs/calibration.md), so the gain is about as low as the exposure allows, with
 * room for a somewhat weaker lamp. The exposure is in the middle of what a
 * P-208II needed at that gain. */
static const struct
{
  int dpi;
  int gain;
  int exposure;
} starting_points[] = {
  { 300, 36, 2100 },
  { 600, 52, 2600 },
};

static int
clamp (int value, int min, int max)
{
  return value < min ? min : value > max ? max : value;
}

/* a / b for b > 0, rounded to the nearest whole number */
static int
divide (int a, int b)
{
  return a >= 0 ? (a + b / 2) / b : -((-a + b / 2) / b);
}

void
p208_default_settings (struct p208_settings *settings)
{
  settings->gain = 0;
  settings->target = 200;
  settings->white = 190;
  settings->fine_lines = 48;
  settings->max_exposure = 3400;
}

int
p208_set (struct p208_settings *settings, const char *name, long value)
{
  const struct
  {
    const char *name;
    int *place;
    int min, max;
  } known[] = {
    { "gain", &settings->gain, 0, P208_GAIN_MAX },
    { "target", &settings->target, P208_TARGET_MIN, P208_TARGET_MAX },
    { "white", &settings->white, P208_WHITE_MIN, P208_WHITE_MAX },
    { "fine-lines", &settings->fine_lines, P208_FINE_LINES_MIN, P208_FINE_LINES_MAX },
    { "max-exposure", &settings->max_exposure, P208_EXPOSURE_MIN, P208_EXPOSURE_MAX },
  };
  size_t i;

  for (i = 0; i < sizeof (known) / sizeof (known[0]); i++) {
    if (strcmp (known[i].name, name))
      continue;
    if (value < known[i].min || value > known[i].max)
      return -1;
    *known[i].place = (int) value;
    return 0;
  }
  return -1;
}

/* --- coarse calibration --------------------------------------------------- */

/* Level below which (from the bottom) or above which (from the top) no more
 * than skip cells lie. */
static int
percentile (const int histogram[256], int skip, int from_top)
{
  int i, count = 0;

  for (i = 0; i < 255; i++) {
    count += histogram[from_top ? 255 - i : i];
    if (count > skip)
      break;
  }
  return from_top ? 255 - i : i;
}

void
p208_read_levels (const unsigned char *data, int cells, int stride,
  int lines, int side, struct p208_levels *levels)
{
  int histogram[P208_CHANNELS][256], all[256];
  int channel, line, cell, i;
  int skip = cells * lines / 200;

  memset (histogram, 0, sizeof (histogram));
  for (line = 0; line < lines; line++)
    for (cell = 0; cell < cells; cell++)
      histogram[cell % P208_CHANNELS][data[(size_t) line * stride + cell]]++;

  for (i = 0; i < 256; i++) {
    all[i] = 0;
    for (channel = 0; channel < P208_CHANNELS; channel++)
      all[i] += histogram[channel][i];
  }
  levels->low[side] = percentile (all, skip, 0);
  levels->high[side] = percentile (all, skip, 1);
  for (channel = 0; channel < P208_CHANNELS; channel++)
    levels->bright[side][channel] =
      percentile (histogram[channel], skip / P208_CHANNELS, 1);
}

/* A measurement in progress: everything the two searches share. */
struct tuning
{
  p208_measure_fn measure;
  void *context;
  struct p208_afe *afe;
  int black[P208_SIDES];        /* levels of the last scan with the lamp off */
  struct p208_levels lit;       /* and of the last one with the lamp on */
  int scans;
};

static int
measure (struct tuning *t, int lamp, struct p208_levels *levels)
{
  t->scans++;
  return t->measure (t->context, t->afe, lamp, levels);
}

/* Lamp off: moves the offset until the darkest cells read just above 0.
 * How far one step of offset moves the level depends on the gain, so the search
 * also remembers which offsets were too low and too high, and stays between.
 * t->black receives the level that is left. */
static enum p208_result
tune_black (struct tuning *t)
{
  struct p208_levels levels;
  int too_low[P208_SIDES] = { -1, -1 };
  int too_high[P208_SIDES] = { OFFSET_MAX + 1, OFFSET_MAX + 1 };
  int side, round, moved = 1, reached = 0;

  for (round = 0; round < MAX_ROUNDS && moved; round++) {
    if (measure (t, 0, &levels))
      return P208_STOPPED;

    moved = 0;
    reached = 1;
    for (side = 0; side < P208_SIDES; side++) {
      int low = levels.low[side];
      int before = t->afe->offset[side];
      int after;

      t->black[side] = levels.high[side];
      if (low >= BLACK_LOW && low <= BLACK_HIGH)
        continue;

      if (low < BLACK_LOW)
        too_low[side] = before;
      else
        too_high[side] = before;
      after = before + (low ? BLACK_AIM - low : OFFSET_CLIPPED_STEP);
      after = clamp (after, too_low[side] + 1, too_high[side] - 1);

      if (after <= too_low[side])
        /* no offset in between: the higher one, which cuts nothing off */
        after = clamp (too_high[side], 0, OFFSET_MAX);
      else
        reached = 0;
      if (after != before && round < MAX_ROUNDS - 1) {
        t->afe->offset[side] = after;
        moved = 1;
      }
    }
  }
  return reached ? P208_OK : P208_NOT_REACHED;
}

/* Lamp on: adjusts the exposure of each colour until the white target reads the
 * wanted level. Light and level are proportional, so this takes few rounds. */
static enum p208_result
tune_light (struct tuning *t, int target, int max_exposure)
{
  int side, channel, round, settled = 0, reached = 0;

  for (round = 0; round < MAX_ROUNDS && !settled; round++) {
    if (measure (t, 1, &t->lit))
      return P208_STOPPED;

    settled = reached = 1;
    for (side = 0; side < P208_SIDES; side++)
      for (channel = 0; channel < P208_CHANNELS; channel++) {
        int level = t->lit.bright[side][channel];
        int signal = level - t->black[side];
        int before = t->afe->exposure[side][channel];
        int after;

        if (abs (level - target) <= LIGHT_TOLERANCE)
          continue;
        reached = 0;

        if (level >= SATURATED)
          after = before / 2;
        else if (signal < MIN_SIGNAL)
          after = before * 4;
        else
          after = divide (before * (target - t->black[side]), signal);
        after = clamp (after, P208_EXPOSURE_MIN, max_exposure);

        if (after == before) {
          /* as bright as it gets: darker than wanted is fine, black is not */
          if (signal < MIN_SIGNAL)
            return P208_NO_LIGHT;
        }
        else if (round < MAX_ROUNDS - 1) {
          t->afe->exposure[side][channel] = after;
          settled = 0;
        }
      }
  }
  return reached ? P208_OK : P208_NOT_REACHED;
}

/* How much the front end amplifies, for a gain register from 0 to 63. */
static double
amplification (int gain)
{
  return 6.0 / (1 + 5 * (P208_GAIN_MAX - gain) / (double) P208_GAIN_MAX);
}

/* For a lamp too weak to reach the target with the longest exposure: raises the
 * gain by what is missing, and a little more, so that the exposure gets some room.
 * Returns 0 if there is nothing to raise. */
static int
raise_gain (struct tuning *t, int target, int max_exposure)
{
  int side, channel, raised = 0;

  for (side = 0; side < P208_SIDES; side++) {
    double missing = 1;
    int *gain = &t->afe->gain[side];
    int before = *gain;
    double wanted;

    for (channel = 0; channel < P208_CHANNELS; channel++) {
      int level = t->lit.bright[side][channel];
      if (t->afe->exposure[side][channel] >= max_exposure
        && level < target - LIGHT_TOLERANCE && level > t->black[side]) {
        double factor = (double) (target - t->black[side]) / (level - t->black[side]);
        if (factor > missing)
          missing = factor;
      }
    }
    if (missing <= 1)
      continue;

    wanted = amplification (*gain) * missing * 1.1;
    while (*gain < P208_GAIN_MAX && amplification (*gain) < wanted)
      (*gain)++;
    if (*gain > before)
      raised = 1;
  }
  return raised;
}

enum p208_result
p208_tune (const struct p208_settings *settings, int dpi, int dimmed,
  p208_measure_fn measure_fn, void *context, struct p208_afe *afe, int *scans)
{
  struct tuning t;
  enum p208_result dark, light;
  int target = dimmed ? settings->target / 2 : settings->target;
  int side, channel, pass = 0;
  size_t i = 0;

  /* the entry for this resolution, or for the next higher one */
  while (i + 1 < sizeof (starting_points) / sizeof (starting_points[0])
    && starting_points[i].dpi < dpi)
    i++;

  for (side = 0; side < P208_SIDES; side++) {
    afe->gain[side] = settings->gain ? settings->gain : starting_points[i].gain;
    afe->offset[side] = OFFSET_START;
    for (channel = 0; channel < P208_CHANNELS; channel++)
      afe->exposure[side][channel] = clamp (
        starting_points[i].exposure / (dimmed ? 2 : 1),
        P208_EXPOSURE_MIN, settings->max_exposure);
  }

  memset (&t, 0, sizeof (t));
  t.measure = measure_fn;
  t.context = context;
  t.afe = afe;

  do {
    dark = tune_black (&t);
    light = dark == P208_STOPPED ? P208_STOPPED
      : tune_light (&t, target, settings->max_exposure);
    /* a gain chosen by the user is kept, and another gain needs another offset */
  } while (light == P208_NOT_REACHED && !settings->gain && ++pass < MAX_PASSES
    && raise_gain (&t, target, settings->max_exposure));
  if (scans)
    *scans = t.scans;
  return light == P208_OK ? dark : light;
}

/* --- fine calibration ----------------------------------------------------- */

int
p208_table_init (struct p208_table *table, int cells)
{
  p208_table_free (table);
  if (cells < 1)
    return -1;
  table->sum[0] = calloc (cells, sizeof (*table->sum[0]));
  table->sum[1] = calloc (cells, sizeof (*table->sum[1]));
  table->squares = calloc (cells, sizeof (*table->squares));
  table->offset = calloc (cells, sizeof (*table->offset));
  table->factor = calloc (cells, sizeof (*table->factor));
  if (!table->sum[0] || !table->sum[1] || !table->squares || !table->offset
    || !table->factor) {
    p208_table_free (table);
    return -1;
  }
  table->cells = cells;
  return 0;
}

void
p208_table_add (struct p208_table *table, int lamp, const unsigned char *line)
{
  unsigned int *sum = table->sum[lamp ? 1 : 0];
  int cell;

  for (cell = 0; cell < table->cells; cell++)
    sum[cell] += line[cell];
  if (lamp)
    for (cell = 0; cell < table->cells; cell++)
      table->squares[cell] += line[cell] * line[cell];
  table->lines[lamp ? 1 : 0]++;
}

int
p208_table_finish (struct p208_table *table, int white)
{
  int cell;

  if (!table->cells || !table->lines[0] || !table->lines[1])
    return -1;

  for (cell = 0; cell < table->cells; cell++) {
    int black = (int) (table->sum[0][cell] * P208_SCALE / table->lines[0]);
    int lit = (int) (table->sum[1][cell] * P208_SCALE / table->lines[1]);
    int signal = lit - black;

    if (signal < MIN_CELL)
      signal = MIN_CELL;
    table->offset[cell] = black;
    table->factor[cell] = white * 65536 / signal;
  }
  table->ready = 1;
  return 0;
}

int
p208_table_noise (const struct p208_table *table)
{
  double lines = table->lines[1], total = 0;
  int cell;

  if (!table->cells || lines < 2)
    return 0;
  for (cell = 0; cell < table->cells; cell++) {
    double mean = table->sum[1][cell] / lines;
    double variance = table->squares[cell] / lines - mean * mean;
    if (variance > 0)
      total += sqrt (variance);
  }
  return (int) (100 * total / table->cells + 0.5);
}

void
p208_table_apply (const struct p208_table *table, unsigned char *line)
{
  int cell;

  if (!table->ready)
    return;

  /* Largest product: 255 * 64 * (255 * 65536 / 1024) = 266 million, fits. */
  for (cell = 0; cell < table->cells; cell++) {
    int value = line[cell] * P208_SCALE - table->offset[cell];

    if (value < 0)
      value = 0;
    value = (value * table->factor[cell] + 32768) >> 16;
    line[cell] = value > 255 ? 255 : value;
  }
}

void
p208_table_free (struct p208_table *table)
{
  free (table->sum[0]);
  free (table->sum[1]);
  free (table->squares);
  free (table->offset);
  free (table->factor);
  memset (table, 0, sizeof (*table));
}
