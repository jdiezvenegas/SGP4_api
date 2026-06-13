/* SPDX-License-Identifier: AGPL-3.0-or-later */

#include "SGP4_interface.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define WGS84_A_KM 6378.137
#define WGS84_F (1.0 / 298.257223563)

static double parse_double(const char *str, int ind1, int ind2);
static double parse_implied_decimal(const char *str, int ind1, int ind2);
static double adjust_t(const struct timeval *t, long long epoch_unix_us);
static int is_leap(int year);
static long long parse_epoch(ElsetRec *rec, const char *str);
static void trim_newline(char *line);
static int read_tle_lines(FILE *f, struct _sat *sat);
static double jd_from_timeval(const struct timeval *t);
static void teme_to_ecef(double r_ecef[3], const double r_teme[3], double jd_ut1);
static void geodetic_to_ecef(double r_ecef[3], const double ground_pos[3]);
static void ecef_to_aer(double aer[3], const double r_ecef[3], const double ground_pos[3]);

int SGP4_read_tle(struct _sat *sat, const char *tle_file)
{
    FILE *f = NULL;
    double xpdotp = 1440.0 / (2.0 * pi);

    if (sat == NULL || tle_file == NULL) {
        return 1;
    }

    memset(sat, 0, sizeof(*sat));

    f = fopen(tle_file, "r");
    if (f == NULL) {
        return 2;
    }

    if (read_tle_lines(f, sat) != 0) {
        fclose(f);
        return 3;
    }

    fclose(f);

    sat->rec.whichconst = wgs72;
    sat->rec.classification = sat->tle1[7];
    strncpy(sat->rec.satid, &sat->tle1[2], 5);
    sat->rec.satid[5] = '\0';
    strncpy(sat->rec.intldesg, &sat->tle1[9], 8);
    sat->rec.intldesg[8] = '\0';

    sat->rec.ndot = parse_implied_decimal(sat->tle1, 35, 44);
    if (sat->tle1[33] == '-') {
        sat->rec.ndot *= -1.0;
    }

    sat->rec.nddot = parse_implied_decimal(sat->tle1, 45, 50);
    if (sat->tle1[44] == '-') {
        sat->rec.nddot *= -1.0;
    }
    sat->rec.nddot *= pow(10.0, parse_double(sat->tle1, 50, 52));

    sat->rec.bstar = parse_implied_decimal(sat->tle1, 54, 59);
    if (sat->tle1[53] == '-') {
        sat->rec.bstar *= -1.0;
    }
    sat->rec.bstar *= pow(10.0, parse_double(sat->tle1, 59, 61));

    sat->rec.elnum = (long)parse_double(sat->tle1, 64, 68);
    sat->rec.inclo = parse_double(sat->tle2, 8, 16) * deg2rad;
    sat->rec.nodeo = parse_double(sat->tle2, 17, 25) * deg2rad;
    sat->rec.ecco = parse_implied_decimal(sat->tle2, 26, 33);
    sat->rec.argpo = parse_double(sat->tle2, 34, 42) * deg2rad;
    sat->rec.mo = parse_double(sat->tle2, 43, 51) * deg2rad;
    sat->rec.no_kozai = parse_double(sat->tle2, 52, 63) / xpdotp;
    sat->rec.revnum = (long)parse_double(sat->tle2, 63, 68);
    sat->rec.ndot /= (xpdotp * 1440.0);
    sat->rec.nddot /= (xpdotp * 1440.0 * 1440.0);
    sat->epoch_unix_us = parse_epoch(&sat->rec, &sat->tle1[18]);

    if (!sgp4init('a', &sat->rec)) {
        return 4;
    }

    return 0;
}

int SGP4_prop(double r[3], double v[3], struct _sat *sat, const struct timeval *t)
{
    double tsince_min = 0.0;

    if (r == NULL || v == NULL || sat == NULL || t == NULL) {
        return 1;
    }

    tsince_min = adjust_t(t, sat->epoch_unix_us);
    if (!sgp4(&sat->rec, tsince_min, r, v)) {
        return sat->rec.error != 0 ? sat->rec.error : 2;
    }

    return 0;
}

int SGP4_teme2aer(double aer[3], const double r_teme[3], const double ground_pos[3], const struct timeval *t)
{
    double jd_ut1 = 0.0;
    double r_ecef[3] = {0.0, 0.0, 0.0};

    if (aer == NULL || r_teme == NULL || ground_pos == NULL || t == NULL) {
        return 1;
    }

    jd_ut1 = jd_from_timeval(t);
    teme_to_ecef(r_ecef, r_teme, jd_ut1);
    ecef_to_aer(aer, r_ecef, ground_pos);
    return 0;
}

static double parse_double(const char *str, int ind1, int ind2)
{
    char tmp[32];
    int cnt = ind2 - ind1;

    if (cnt <= 0 || cnt >= (int)sizeof(tmp)) {
        return 0.0;
    }

    strncpy(tmp, &str[ind1], cnt);
    tmp[cnt] = '\0';
    return strtod(tmp, NULL);
}

static double parse_implied_decimal(const char *str, int ind1, int ind2)
{
    char tmp[32];
    int cnt = ind2 - ind1;

    if (cnt <= 0 || cnt + 2 >= (int)sizeof(tmp)) {
        return 0.0;
    }

    tmp[0] = '0';
    tmp[1] = '.';
    strncpy(&tmp[2], &str[ind1], cnt);
    tmp[cnt + 2] = '\0';
    return strtod(tmp, NULL);
}

static double adjust_t(const struct timeval *t, long long epoch_unix_us)
{
    long long now_unix_us = 0;

    now_unix_us = (long long)t->tv_sec * 1000000LL + (long long)t->tv_usec;
    return (double)(now_unix_us - epoch_unix_us) / 60000000.0;
}

static int is_leap(int year)
{
    if ((year % 4) != 0) {
        return FALSE;
    }
    if ((year % 100) != 0) {
        return TRUE;
    }
    return (year % 400) == 0 ? TRUE : FALSE;
}

static long long parse_epoch(ElsetRec *rec, const char *str)
{
    char tmp[16];
    char tmp2[16];
    int year = 0;
    int full_year = 0;
    int day_of_year = 0;
    int doy_for_calendar = 0;
    int hr = 0;
    int mn = 0;
    int sc = 0;
    int milli = 0;
    int mon = 0;
    int day = 0;
    int ind = 0;
    int days[12] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    double dfrac = 0.0;
    double sec = 0.0;
    double diff = 0.0;
    double diff2 = 0.0;

    memcpy(tmp, str, 14);
    tmp[14] = '\0';

    strncpy(tmp2, tmp, 2);
    tmp2[2] = '\0';
    year = atoi(tmp2);
    rec->epochyr = year;
    full_year = year > 56 ? year + 1900 : year + 2000;

    strncpy(tmp2, &tmp[2], 3);
    tmp2[3] = '\0';
    day_of_year = atoi(tmp2);
    doy_for_calendar = day_of_year;

    tmp2[0] = '0';
    strncpy(&tmp2[1], &tmp[5], 9);
    tmp2[10] = '\0';
    dfrac = strtod(tmp2, NULL);
    rec->epochdays = day_of_year + dfrac;

    dfrac *= 24.0;
    hr = (int)dfrac;
    dfrac = 60.0 * (dfrac - hr);
    mn = (int)dfrac;
    dfrac = 60.0 * (dfrac - mn);
    sc = (int)dfrac;
    dfrac = 1000.0 * (dfrac - sc);
    milli = (int)dfrac;
    sec = (double)sc + (double)milli / 1000.0;

    if (is_leap(full_year)) {
        days[1] = 29;
    }

    while (ind < 12 && doy_for_calendar > days[ind]) {
        doy_for_calendar -= days[ind];
        ind++;
    }
    mon = ind + 1;
    day = doy_for_calendar;

    jday(full_year, mon, day, hr, mn, sec, &rec->jdsatepoch, &rec->jdsatepochF);

    diff = rec->jdsatepoch - 2440587.5;
    diff2 = 86400000000.0 * rec->jdsatepochF;
    diff *= 86400000000.0;

    return (long long)diff + (long long)diff2;
}

static void trim_newline(char *line)
{
    size_t len = strlen(line);

    while (len > 0 && (line[len - 1] == '\n' || line[len - 1] == '\r')) {
        line[len - 1] = '\0';
        len--;
    }
}

static int read_tle_lines(FILE *f, struct _sat *sat)
{
    char line[256];

    if (fgets(line, sizeof(line), f) == NULL) {
        return 1;
    }
    trim_newline(line);

    if (line[34] == '.') {
        sat->tle0[0] = '\0';
        strncpy(sat->tle1, line, TLE_LINE_WIDTH - 1);
        sat->tle1[TLE_LINE_WIDTH - 1] = '\0';

        if (fgets(line, sizeof(line), f) == NULL) {
            return 1;
        }
        trim_newline(line);
        strncpy(sat->tle2, line, TLE_LINE_WIDTH - 1);
        sat->tle2[TLE_LINE_WIDTH - 1] = '\0';
        return 0;
    }

    strncpy(sat->tle0, line, TLE_LINE_WIDTH - 1);
    sat->tle0[TLE_LINE_WIDTH - 1] = '\0';

    if (fgets(line, sizeof(line), f) == NULL) {
        return 1;
    }
    trim_newline(line);
    strncpy(sat->tle1, line, TLE_LINE_WIDTH - 1);
    sat->tle1[TLE_LINE_WIDTH - 1] = '\0';

    if (fgets(line, sizeof(line), f) == NULL) {
        return 1;
    }
    trim_newline(line);
    strncpy(sat->tle2, line, TLE_LINE_WIDTH - 1);
    sat->tle2[TLE_LINE_WIDTH - 1] = '\0';

    return 0;
}

static double jd_from_timeval(const struct timeval *t)
{
    double unix_seconds = 0.0;

    unix_seconds = (double)t->tv_sec + (double)t->tv_usec / 1000000.0;
    return unix_seconds / 86400.0 + 2440587.5;
}

static void teme_to_ecef(double r_ecef[3], const double r_teme[3], double jd_ut1)
{
    double gmst = 0.0;
    double cos_gmst = 0.0;
    double sin_gmst = 0.0;

    gmst = gstime(jd_ut1);
    cos_gmst = cos(gmst);
    sin_gmst = sin(gmst);

    /* Vallado TEME -> PEF with xp = yp = 0, so PEF ~= ECEF. */
    r_ecef[0] = cos_gmst * r_teme[0] + sin_gmst * r_teme[1];
    r_ecef[1] = -sin_gmst * r_teme[0] + cos_gmst * r_teme[1];
    r_ecef[2] = r_teme[2];
}

static void geodetic_to_ecef(double r_ecef[3], const double ground_pos[3])
{
    double lat = ground_pos[0];
    double lon = ground_pos[1];
    double alt = ground_pos[2];
    double e2 = 0.0;
    double sin_lat = 0.0;
    double cos_lat = 0.0;
    double sin_lon = 0.0;
    double cos_lon = 0.0;
    double c = 0.0;
    double s = 0.0;
    double achcp = 0.0;

    e2 = WGS84_F * (2.0 - WGS84_F);
    sin_lat = sin(lat);
    cos_lat = cos(lat);
    sin_lon = sin(lon);
    cos_lon = cos(lon);
    c = 1.0 / sqrt(1.0 - e2 * sin_lat * sin_lat);
    s = (1.0 - e2) * c;
    achcp = (WGS84_A_KM * c + alt) * cos_lat;

    r_ecef[0] = achcp * cos_lon;
    r_ecef[1] = achcp * sin_lon;
    r_ecef[2] = (WGS84_A_KM * s + alt) * sin_lat;
}

static void ecef_to_aer(double aer[3], const double r_ecef[3], const double ground_pos[3])
{
    double site_ecef[3] = {0.0, 0.0, 0.0};
    double rho[3] = {0.0, 0.0, 0.0};
    double lat = ground_pos[0];
    double lon = ground_pos[1];
    double sin_lat = 0.0;
    double cos_lat = 0.0;
    double sin_lon = 0.0;
    double cos_lon = 0.0;
    double east = 0.0;
    double north = 0.0;
    double up = 0.0;

    geodetic_to_ecef(site_ecef, ground_pos);

    rho[0] = r_ecef[0] - site_ecef[0];
    rho[1] = r_ecef[1] - site_ecef[1];
    rho[2] = r_ecef[2] - site_ecef[2];

    sin_lat = sin(lat);
    cos_lat = cos(lat);
    sin_lon = sin(lon);
    cos_lon = cos(lon);

    east = -sin_lon * rho[0] + cos_lon * rho[1];
    north = -sin_lat * cos_lon * rho[0] - sin_lat * sin_lon * rho[1] + cos_lat * rho[2];
    up = cos_lat * cos_lon * rho[0] + cos_lat * sin_lon * rho[1] + sin_lat * rho[2];

    aer[0] = atan2(east, north);
    if (aer[0] < 0.0) {
        aer[0] += twopi;
    }
    aer[2] = sqrt(east * east + north * north + up * up);
    aer[1] = atan2(up, sqrt(east * east + north * north));
}
