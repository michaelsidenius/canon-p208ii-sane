/* check.h - the few lines of test framework these tests need.
 * Copyright (C) 2026 Michael Sidenius
 * SPDX-License-Identifier: GPL-2.0-or-later WITH SANE-exception
 */
#ifndef CHECK_H
#define CHECK_H

#include <stdio.h>

static int check_count, check_failed;

/* Counts a check; prints the first 20 that fail. */
#define CHECK(condition) \
  check_report ((condition) ? 1 : 0, __FILE__, __LINE__, #condition)

/* The value must lie within distance of the one expected. */
#define CHECK_NEAR(value, expected, distance) do { \
    double v_ = (value), e_ = (expected); \
    char text_[160]; \
    snprintf (text_, sizeof (text_), "%s is %g, expected %g +- %g", #value, v_, \
      e_, (double) (distance)); \
    check_report (v_ >= e_ - (distance) && v_ <= e_ + (distance), __FILE__, \
      __LINE__, text_); \
  } while (0)

static void
check_report (int ok, const char *file, int line, const char *text)
{
  check_count++;
  if (!ok && ++check_failed <= 20)
    fprintf (stderr, "%s:%d: FAILED: %s\n", file, line, text);
}

/* Prints the result; returns the exit code for main(). */
static int
check_summary (const char *name)
{
  printf ("%s: %d checks, %d failed\n", name, check_count, check_failed);
  return check_failed ? 1 : 0;
}

#endif
