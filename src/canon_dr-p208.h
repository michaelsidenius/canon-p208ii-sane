/* canon_dr-p208.h - light calibration for the Canon P-208 and P-208II.
 *
 * This file is part of canon-p208ii-sane, an addition to the canon_dr backend
 * of SANE (https://gitlab.com/sane-project/backends).
 *
 * Copyright (C) 2026 Michael Sidenius
 * SPDX-License-Identifier: GPL-2.0-or-later WITH SANE-exception
 * (see LICENSE; the exception is the one in backend/canon_dr.c)
 *
 * Why this module exists
 * ----------------------
 * The general calibration in canon_dr.c computes an offset of -2 for these
 * scanners. It is sent as 254, close to the top of the range, and the gain
 * chosen after that is so high that paper and pale print are cut off at full
 * white (SANE report 911). This module replaces that step for these models.
 *
 * It knows nothing about USB, SCSI or SANE. The caller passes in a function
 * that sets the front end and reads a few lines, so the same code runs against
 * the scanner and against a simulated sensor (tests/).
 *
 * Two parts:
 *   coarse  p208_tune()    one offset, gain and exposure per side, set in the
 *                          scanner's analogue front end
 *   fine    p208_table_*() one offset and gain per sensor cell, applied in
 *                          software to every scan line
 */
#ifndef CANON_DR_P208_H
#define CANON_DR_P208_H

#include <stddef.h>

#define P208_SIDES 2
#define P208_CHANNELS 3

/* Ranges accepted from the configuration file. */
#define P208_GAIN_MIN 1
#define P208_GAIN_MAX 63        /* the register has no effect above this */
#define P208_TARGET_MIN 60
#define P208_TARGET_MAX 240
#define P208_WHITE_MIN 60
#define P208_WHITE_MAX 255
#define P208_FINE_LINES_MIN 8
#define P208_FINE_LINES_MAX 256
#define P208_EXPOSURE_MIN 1
#define P208_EXPOSURE_MAX 4000

/* What a user can choose. All levels are on the 0-255 scale of the scan data. */
struct p208_settings
{
  int gain;          /* analogue gain; 0 = low, and raised if the lamp is weak */
  int target;        /* raw level the built-in white target should read */
  int white;         /* level that target has in the finished image; paper is
                      * brighter than the target, so leave room above it */
  int fine_lines;    /* lines averaged for each fine table */
  int max_exposure;  /* longest exposure to use, in the scanner's own unit */
};

/* Settings of the analogue front end, as sent to the scanner. */
struct p208_afe
{
  int gain[P208_SIDES];
  int offset[P208_SIDES];
  int exposure[P208_SIDES][P208_CHANNELS];
};

/* What one calibration scan showed. The most extreme 0.5 % of the cells are
 * left out: dust and defective cells must not steer the calibration. */
struct p208_levels
{
  int low[P208_SIDES];                      /* darkest cell */
  int high[P208_SIDES];                     /* brightest cell */
  int bright[P208_SIDES][P208_CHANNELS];    /* brightest cell of each colour */
};

/* Sends *afe to the scanner, makes a short scan with the lamp on or off, and
 * fills in *levels. Returns 0, or any other value to stop the calibration. */
typedef int (*p208_measure_fn) (void *context, const struct p208_afe *afe,
  int lamp, struct p208_levels *levels);

enum p208_result
{
  P208_OK = 0,
  P208_NOT_REACHED,  /* usable, but further from the target than wanted */
  P208_NO_LIGHT,     /* the lamp makes no difference: unusable */
  P208_STOPPED       /* the measuring function returned an error */
};

/* Fills in the defaults. */
void p208_default_settings (struct p208_settings *settings);

/* Sets one value by the name used in the configuration file ("p208-white" is
 * passed as "white"). Returns 0, or -1 if the name is unknown or the value is
 * out of range; the settings are then unchanged. */
int p208_set (struct p208_settings *settings, const char *name, long value);

/* Reads the levels of one side from scan data with RGB triplets.
 * cells = bytes to look at per line, stride = bytes from line to line. */
void p208_read_levels (const unsigned char *data, int cells, int stride,
  int lines, int side, struct p208_levels *levels);

/* Coarse calibration. dpi picks the starting point; dimmed = 1 halves the light,
 * for modes where the scanner lights all three colours at once. If the longest
 * exposure is not enough and settings->gain is 0, the gain is raised. *afe receives
 * the result and is what the last measurement used. *scans, if not NULL,
 * receives the number of calibration scans made. */
enum p208_result p208_tune (const struct p208_settings *settings, int dpi,
  int dimmed, p208_measure_fn measure, void *context, struct p208_afe *afe,
  int *scans);

/* Fine calibration of one side. Zero-filled memory is a valid, empty table. */
struct p208_table
{
  int cells;           /* bytes per line; 0 = empty, lines are left unchanged */
  int lines[2];        /* number of lines collected, [0] lamp off, [1] lamp on */
  unsigned int *sum[2];/* sum of the collected lines, per cell */
  unsigned int *squares; /* sum of the squares, lamp on */
  int *offset;         /* black level per cell, times P208_SCALE */
  int *factor;         /* multiplier per cell, times 65536 / P208_SCALE */
  int ready;
};

/* Makes an empty table for lines of this many bytes. 0, or -1 if out of memory. */
int p208_table_init (struct p208_table *table, int cells);

/* Adds one line of a calibration scan. */
void p208_table_add (struct p208_table *table, int lamp, const unsigned char *line);

/* Turns the collected lines into corrections. white as in p208_settings.
 * 0, or -1 if lines with the lamp off or on are missing. */
int p208_table_finish (struct p208_table *table, int white);

/* How much a cell varies from line to line with the lamp on, in hundredths of a
 * level: the average over all cells of the standard deviation. Lower is better.
 * Only for the log. */
int p208_table_noise (const struct p208_table *table);

/* Corrects one scan line in place. Does nothing unless the table is finished. */
void p208_table_apply (const struct p208_table *table, unsigned char *line);

/* Releases the memory and makes the table empty again. */
void p208_table_free (struct p208_table *table);

#endif
