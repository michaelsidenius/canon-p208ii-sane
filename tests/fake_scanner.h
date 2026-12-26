/* fake_scanner.h - a P-208II made of software, in place of sanei_usb.
 *
 * Copyright (C) 2026 Michael Sidenius
 * SPDX-License-Identifier: GPL-2.0-or-later WITH SANE-exception
 *
 * It implements the sanei_usb_* functions the driver calls, answers the commands a
 * P-208II answers, rejects those it rejects, and delivers images from the simulated
 * sensor in the scanner's own byte order. The replies to INQUIRY are the ones of a
 * real P-208II (firmware 2.03).
 */
#ifndef FAKE_SCANNER_H
#define FAKE_SCANNER_H

#include "sensor.h"

struct fake_scanner
{
  /* set by the test */
  int plugged_in;
  int sheets;               /* sheets in the feeder */
  double paper_mm;          /* length of a sheet; the image ends there */
  int fail_after;           /* USB transfers until it is unplugged; -1 = never */
  struct sensor sensor[2];
  /* reflection of the page (white target = 1) at a place given in mm */
  double (*page) (int side, double x_mm, double y_mm, int colour);

  /* seen by the scanner */
  int calibration_scans;
  int page_scans;
  int rejected;             /* commands a P-208II refuses */
  int halted;               /* USB pipe waits for clear_halt */
};

extern struct fake_scanner fake;

/* Back to a scanner that is plugged in and has no paper. */
void fake_reset (void);

#endif
