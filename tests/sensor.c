/* sensor.c - see sensor.h
 * Copyright (C) 2026 Michael Sidenius
 * SPDX-License-Identifier: GPL-2.0-or-later WITH SANE-exception
 */
#include "sensor.h"

struct sensor
sensor_typical (void)
{
  struct sensor sensor = { 1.0, { 1.05, 0.93, 1.08 }, 128, 1.5, 0.45, 1, 1 };
  return sensor;
}

double
sensor_random (unsigned int *seed)
{
  *seed = *seed * 1664525u + 1013904223u;
  return (*seed >> 8) / 16777216.0;
}

int
sensor_read (struct sensor *sensor, int gain, int offset, int exposure,
  int cell, int lamp, double reflection)
{
  int register_value = gain > 63 ? 63 : gain;
  double amplification = 6.0 / (1 + 5 * (63 - register_value) / 63.0);
  /* fixed for each cell: a pattern that does not repeat with the colours */
  double weak = ((cell / 3 * 37 + cell / 3 / 144 * 11) % 101) / 100.0;
  double light = 0, level;

  if (lamp && sensor->lamp_works)
    light = 0.0485 * exposure * sensor->brightness * sensor->balance[cell % 3]
      * (1 - sensor->cell_spread * weak) * reflection;
  level = amplification * (light + 0.27 * (offset - sensor->neutral)
    + 0.02 * ((cell / 3) % 50));
  level += (sensor_random (&sensor->seed) - 0.5) * sensor->noise * amplification;
  return level < 0 ? 0 : level > 255 ? 255 : (int) (level + 0.5);
}
