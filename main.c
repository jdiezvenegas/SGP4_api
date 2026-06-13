/* SPDX-License-Identifier: AGPL-3.0-or-later */

#include <stdio.h>
#include <sys/time.h>

#include "SGP4_interface.h"

#define MADRID_LAT (40.4168 * deg2rad)
#define MADRID_LON (-3.7038 * deg2rad)
#define MADRID_ALT 0.667

int main(int argc, char **argv)
{
    const char *tle_file = "iss.tle";
    struct _sat sat = {0};
    struct timeval t = {0};
    double r[3] = {0.0, 0.0, 0.0};
    double v[3] = {0.0, 0.0, 0.0};
    double aer[3] = {0.0, 0.0, 0.0};
    double ground_pos[3] = {MADRID_LAT, MADRID_LON, MADRID_ALT};

    if (argc > 1) {
        tle_file = argv[1];
    }

    gettimeofday(&t, NULL);

    if (SGP4_read_tle(&sat, tle_file) != 0) {
        fprintf(stderr, "Could not read TLE file: %s\n", tle_file);
        return 1;
    }

    if (SGP4_prop(r, v, &sat, &t) != 0) {
        fprintf(stderr, "Could not propagate satellite state\n");
        return 1;
    }

    if (SGP4_teme2aer(aer, r, ground_pos, &t) != 0) {
        fprintf(stderr, "Could not convert TEME to AER\n");
        return 1;
    }

    printf("TEME position [km]:  %.6f %.6f %.6f\n", r[0], r[1], r[2]);
    printf("TEME velocity [km/s]: %.6f %.6f %.6f\n", v[0], v[1], v[2]);
    printf("Azimuth [deg]:   %.6f\n", aer[0] / deg2rad);
    printf("Elevation [deg]: %.6f\n", aer[1] / deg2rad);
    printf("Range [km]:      %.6f\n", aer[2]);

    return 0;
}
