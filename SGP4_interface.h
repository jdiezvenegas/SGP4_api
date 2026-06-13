/* SPDX-License-Identifier: AGPL-3.0-or-later */

#ifndef __sgp4interfaceheader__
#define __sgp4interfaceheader__

#include <sys/time.h>

#include "SGP4.h"

#define TLE_LINE_WIDTH 70

struct _sat {
    char tle0[TLE_LINE_WIDTH];
    char tle1[TLE_LINE_WIDTH];
    char tle2[TLE_LINE_WIDTH];
    long long epoch_unix_us;
    ElsetRec rec;
};

int SGP4_read_tle(struct _sat *sat, const char *tle_file);
int SGP4_prop(double r[3], double v[3], struct _sat *sat, const struct timeval *t);
/* ground_pos = {lat_rad, lon_rad, alt_km}, aer = {az_rad, el_rad, range_km} */
int SGP4_teme2aer(double aer[3], const double r_teme[3], const double ground_pos[3], const struct timeval *t);

#endif
