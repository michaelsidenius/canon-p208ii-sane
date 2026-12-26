/* sensor.h - a simulated light sensor, shared by the tests.
 *
 * Copyright (C) 2026 Michael Sidenius
 * SPDX-License-Identifier: GPL-2.0-or-later WITH SANE-exception
 *
 * The behaviour follows measurements on real P-208II scanners (SANE report 911 and
 * docs/calibration.md): level = black(offset, gain) + amplification(gain) x light,
 * a gain register that stops working at 63, black levels that are cut off at 0
 * below an offset of about 0x80, and cells that differ in sensitivity.
 */
#ifndef SENSOR_H
#define SENSOR_H

struct sensor
{
  double brightness;      /* 1 = typical, sensitivity and lamp together */
  double balance[3];      /* of the colours, 1 = equal */
  double neutral;         /* offset register that gives black level 0 */
  double noise;           /* largest deviation at gain 0, in levels */
  double cell_spread;     /* sensitivity goes from 1 - spread to 1 */
  int lamp_works;
  unsigned int seed;
};

/* A typical scanner. */
struct sensor sensor_typical (void);

/* Reading of one cell (0-255). cell counts bytes across the line, so cell % 3 is
 * the colour. reflection: 0 = black, 1 = the built-in white target. */
int sensor_read (struct sensor *sensor, int gain, int offset, int exposure,
  int cell, int lamp, double reflection);

/* Repeatable random number, 0 <= x < 1. */
double sensor_random (unsigned int *seed);

#endif
