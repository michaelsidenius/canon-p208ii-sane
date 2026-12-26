/* fake_scanner.c - see fake_scanner.h
 * Copyright (C) 2026 Michael Sidenius
 * SPDX-License-Identifier: GPL-2.0-or-later WITH SANE-exception
 */
#include <stdlib.h>
#include <string.h>

#include "sane/sane.h"
#include "sane/sanei_usb.h"
#include "sane/sanei_scsi.h"

#include "fake_scanner.h"

#define HEADER 12           /* bytes in front of commands and data on USB */
#define CHECK_CONDITION 2   /* status that makes the driver ask for sense data */

struct fake_scanner fake;

static struct
{
  unsigned char command[12];
  int gain[2][3], offset[2][3], exposure[2][3];
  int dpi_x, dpi_y, width, length, composition;
  int page_loaded;
  enum { IDLE, LAMP_OFF, LAMP_ON, PAGE } scanning;
  int row;                  /* next image row */
  unsigned char *line;      /* one row of both sides, as sent over USB */
  size_t line_size, line_used;
  unsigned char reply[256];
  size_t reply_size;
  int status;
  unsigned char sense[14];
} state;

static const unsigned char inquiry_standard[48] =
  "\x06\x00\x02\x02\x3b\x00\x00\x10" "CANON   " "P-208II         " "2.03";
static const unsigned char inquiry_limits[30] = {
  0x06, 0xf0, 0x02, 0x00, 0x2b, 0x02, 0x58, 0x02, 0x58, 0x00, 0x02, 0x58, 0x02, 0x58, 0x00, 0x64,
  0x00, 0x64, 0x29, 0xd4, 0x00, 0x00, 0x13, 0xf0, 0x00, 0x00, 0x20, 0xd0, 0x18, 0x00
};

void
fake_reset (void)
{
  free (state.line);
  memset (&state, 0, sizeof (state));
  memset (&fake, 0, sizeof (fake));
  fake.plugged_in = 1;
  fake.fail_after = -1;
  fake.paper_mm = 1000;
  fake.sensor[0] = fake.sensor[1] = sensor_typical ();
  fake.sensor[1].seed = 2;
}

static int
number (const unsigned char *bytes, int count)
{
  int i, value = 0;
  for (i = 0; i < count; i++)
    value = value << 8 | bytes[i];
  return value;
}

static void
refuse (int key, int code)
{
  memset (state.sense, 0, sizeof (state.sense));
  state.sense[0] = 0xf0;
  state.sense[2] = (unsigned char) key;
  state.sense[7] = 6;
  state.sense[12] = (unsigned char) code;
  state.status = CHECK_CONDITION;
}

static void
reply (const void *data, size_t size)
{
  memset (state.reply, 0, sizeof (state.reply));
  if (data)
    memcpy (state.reply, data, size);
  state.reply_size = size;
}

/* One row as the scanner sends it: the bytes of front and back alternate; the front
 * is sent as RRR GGG BBB, the back the same but from right to left. */
static void
make_row (void)
{
  int colours = state.composition == 5 ? 3 : 1;
  int side, colour, x;
  double y_mm = state.row * 25.4 / state.dpi_y;

  state.line_size = (size_t) state.width * colours * 2;
  state.line = realloc (state.line, state.line_size);
  for (side = 0; side < 2; side++)
    for (colour = 0; colour < colours; colour++)
      for (x = 0; x < state.width; x++) {
        int from = side ? state.width - 1 - x : x;
        double reflection = 1;
        int value;
        if (state.scanning == PAGE)
          reflection = fake.page (side, x * 25.4 / state.dpi_x, y_mm, colour);
        value = sensor_read (&fake.sensor[side], state.gain[side][colour],
          state.offset[side][colour],
          /* gray: all three colours light up at once */
          colours == 3 ? state.exposure[side][colour] : 2 * state.exposure[side][1],
          3 * x + colour, state.scanning != LAMP_OFF, reflection);
        state.line[2 * ((size_t) colour * state.width + from) + side] = (unsigned char) value;
      }
  state.row++;
  state.line_used = 0;
}

static int
rows_left (void)
{
  int rows = state.length * state.dpi_y / 1200;
  if (state.scanning == PAGE && rows > fake.paper_mm * state.dpi_y / 25.4)
    rows = (int) (fake.paper_mm * state.dpi_y / 25.4);
  return rows - state.row;
}

static size_t
read_image (unsigned char *buffer, size_t wanted)
{
  size_t done = 0;

  while (done < wanted) {
    size_t part;
    if (!state.line || state.line_used == state.line_size) {
      if (rows_left () <= 0)
        break;
      make_row ();
    }
    part = state.line_size - state.line_used;
    if (part > wanted - done)
      part = wanted - done;
    memcpy (buffer + done, state.line + state.line_used, part);
    state.line_used += part;
    done += part;
  }
  if (done < wanted) {
    /* end of page: "the last bytes were not used" */
    size_t rest = wanted - done;
    refuse (0, 0);
    state.sense[2] = 0x20;
    state.sense[3] = (unsigned char) (rest >> 24);
    state.sense[4] = (unsigned char) (rest >> 16);
    state.sense[5] = (unsigned char) (rest >> 8);
    state.sense[6] = (unsigned char) rest;
  }
  return done;
}

static void
command (const unsigned char *c)
{
  memcpy (state.command, c, sizeof (state.command));
  state.status = 0;
  state.reply_size = 0;
  switch (c[0]) {
    case 0x00:                              /* test unit ready */
      break;
    case 0x03:                              /* request sense */
      reply (state.sense, sizeof (state.sense));
      break;
    case 0x12:                              /* inquiry */
      if (c[1] & 1)
        reply (inquiry_limits, sizeof (inquiry_limits));
      else
        reply (inquiry_standard, sizeof (inquiry_standard));
      break;
    case 0x28:                              /* read */
      if (c[2] == 0x84 || c[2] == 0x8c)     /* panel, counters */
        reply (NULL, (size_t) number (c + 6, 3));
      else if (c[2] == 0x8b) {              /* paper sensor */
        reply (NULL, 1);
        state.reply[0] = fake.sheets > 0;
      }
      else if (c[2] != 0x00) {              /* anything else but an image */
        fake.rejected++;
        refuse (5, 0x24);
      }
      break;
    case 0x31:                              /* object position: feed or eject */
      state.scanning = IDLE;
      state.page_loaded = 0;
      if (c[1] & 7) {
        if (fake.sheets > 0) {
          fake.sheets--;
          state.page_loaded = 1;
        }
        else
          refuse (3, 0x3a);
      }
      break;
    case 0x1b: case 0x24: case 0x2a: case 0xd6: case 0xe1:
      break;                                /* act on the data that follows */
    default:
      fake.rejected++;
      refuse (5, 0x20);
  }
}

static void
data (const unsigned char *d, size_t size)
{
  int side, colour;

  switch (state.command[0]) {
    case 0x1b:                              /* scan */
      state.scanning = d[0] == 0xff ? LAMP_OFF : d[0] == 0xfe ? LAMP_ON : PAGE;
      state.row = 0;
      state.line_used = state.line_size;
      if (state.scanning != PAGE)
        fake.calibration_scans++;
      else if (state.page_loaded)
        fake.page_scans++;
      else
        refuse (3, 0x3a);
      break;
    case 0x24:                              /* set window */
      d += 8;
      state.dpi_x = number (d + 2, 2);
      state.dpi_y = number (d + 4, 2);
      state.width = number (d + 0x0e, 4) * state.dpi_x / 1200;
      state.length = number (d + 0x12, 4);
      state.composition = d[0x19];
      if (state.dpi_x != 300 && state.dpi_x != 600) {
        fake.rejected++;
        refuse (5, 0x26);
      }
      break;
    case 0xe1:                              /* analogue front end */
      if (size < 0x22 || state.command[5] != 3) {
        fake.rejected++;
        refuse (5, 0x26);
        break;
      }
      for (side = 0; side < 2; side++)
        for (colour = 0; colour < 3; colour++) {
          const unsigned char *s = d + side * 0x14;
          state.gain[side][colour] = s[colour];
          state.offset[side][colour] = s[4 + colour];
          state.exposure[side][colour] = number (s + 8 + 2 * colour, 2);
        }
      break;
    default:
      break;
  }
}

/* --- the functions the driver calls --------------------------------------- */

/* Counts a transfer; 0 if the scanner is no longer there. */
static int
connected (void)
{
  if (fake.fail_after == 0)
    fake.plugged_in = 0;
  else if (fake.fail_after > 0)
    fake.fail_after--;
  return fake.plugged_in;
}

void sanei_usb_init (void) { }
void sanei_usb_exit (void) { }
void sanei_usb_set_timeout (SANE_Int timeout) { (void) timeout; }
void sanei_usb_close (SANE_Int dn) { (void) dn; }

SANE_Status
sanei_usb_open (SANE_String_Const name, SANE_Int *dn)
{
  (void) name;
  *dn = 1;
  return fake.plugged_in ? SANE_STATUS_GOOD : SANE_STATUS_INVAL;
}

void
sanei_usb_attach_matching_devices (const char *name,
  SANE_Status (*attach) (const char *dev))
{
  if (fake.plugged_in && strstr (name, "0x1083 0x165f"))
    attach ("libusb:001:001");
}

SANE_Status
sanei_usb_clear_halt (SANE_Int dn)
{
  (void) dn;
  fake.halted = 0;
  return fake.plugged_in ? SANE_STATUS_GOOD : SANE_STATUS_INVAL;
}

SANE_Status
sanei_usb_write_bulk (SANE_Int dn, const SANE_Byte *buffer, size_t *size)
{
  (void) dn;
  if (!connected ()) {
    *size = 0;
    return SANE_STATUS_IO_ERROR;
  }
  if (buffer[5] == 1)
    command (buffer + HEADER);
  else
    data (buffer + HEADER, *size - HEADER);
  return SANE_STATUS_GOOD;
}

SANE_Status
sanei_usb_read_bulk (SANE_Int dn, SANE_Byte *buffer, size_t *size)
{
  (void) dn;
  if (!connected () || fake.halted) {
    *size = 0;
    return SANE_STATUS_IO_ERROR;
  }
  if (state.command[0] == 0x28 && state.command[2] == 0 && *size != 4) {
    size_t wanted = *size;
    *size = read_image (buffer, wanted);
    return *size ? SANE_STATUS_GOOD : SANE_STATUS_EOF;
  }
  if (state.reply_size) {
    if (*size > state.reply_size)
      *size = state.reply_size;
    memcpy (buffer, state.reply, *size);
    state.reply_size = 0;
    return SANE_STATUS_GOOD;
  }
  if (*size != 4) {
    /* the driver waits for data that a refused command does not have */
    fake.halted = 1;
    *size = 0;
    return SANE_STATUS_IO_ERROR;
  }
  memset (buffer, 0, 4);
  buffer[3] = (unsigned char) state.status;
  return SANE_STATUS_GOOD;
}

/* The driver also supports SCSI scanners; nothing here uses that. */
SANE_Status
sanei_scsi_open_extended (const char *dev, int *fd, SANEI_SCSI_Sense_Handler handler,
  void *arg, int *size)
{
  (void) dev; (void) fd; (void) handler; (void) arg; (void) size;
  return SANE_STATUS_UNSUPPORTED;
}

void sanei_scsi_close (int fd) { (void) fd; }

SANE_Status
sanei_scsi_cmd2 (int fd, const void *cmd, size_t cmd_size, const void *src,
  size_t src_size, void *dst, size_t *dst_size)
{
  (void) fd; (void) cmd; (void) cmd_size; (void) src; (void) src_size;
  (void) dst; (void) dst_size;
  return SANE_STATUS_UNSUPPORTED;
}

void
sanei_scsi_find_devices (const char *vendor, const char *model, const char *type,
  int bus, int channel, int id, int lun, SANE_Status (*attach) (const char *dev))
{
  (void) vendor; (void) model; (void) type; (void) bus; (void) channel;
  (void) id; (void) lun; (void) attach;
}
