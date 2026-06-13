# SGP4_api@

Small C wrapper around Vallado's `SGP4` implementation for:

- reading a TLE file
- propagating to the current time
- converting the propagated `TEME` position into azimuth, elevation and range for a ground site

The current example in [main.c](/home/jacobo/hector_sgp4/sgp4-master/src/c/main.c) uses Madrid, Spain as the observer position.

## Files

- `SGP4.c`, `SGP4.h`: core `SGP4` implementation
- `SGP4_interface.c`, `SGP4_interface.h`: local wrapper API
- `main.c`: minimal executable example
- `download_sats.sh`: helper script to download TLE files from CelesTrak
- `Makefile`: build and run helper

## Build

```bash
make compile
```

This produces the executable:

```bash
./test_sgp4
```

The default target:

```bash
make
```

currently runs:

1. `make compile`
2. `make bin`

## Download a TLE

Example for the ISS:

```bash
./download_sats.sh
```

or explicitly:

```bash
./download_sats.sh iss.tle 25544
```

The script always writes a file with `.tle` extension.

## Run

After downloading a TLE:

```bash
make
```

This will:

1. compile the project
2. run `./test_sgp4 iss.tle`

Or explicitly:

```bash
./test_sgp4 iss.tle
```

## Interface

The public wrapper API is defined in [SGP4_interface.h](/home/jacobo/hector_sgp4/sgp4-master/src/c/SGP4_interface.h).

```c
struct _sat {
    char tle0[TLE_LINE_WIDTH];
    char tle1[TLE_LINE_WIDTH];
    char tle2[TLE_LINE_WIDTH];
    long long epoch_unix_us;
    ElsetRec rec;
};

int SGP4_read_tle(struct _sat *sat, const char *tle_file);
int SGP4_prop(double r[3], double v[3], struct _sat *sat, const struct timeval *t);
int SGP4_teme2aer(double aer[3], const double r_teme[3], const double ground_pos[3], const struct timeval *t);
```

Function roles:

- `SGP4_read_tle()`: reads a 2-line or 3-line TLE file, detects whether the first line is a name, parses the orbital elements, prepares `ElsetRec`, and calls `sgp4init()`
- `SGP4_prop()`: computes the time difference in minutes from the TLE epoch to the requested `struct timeval`, then calls `sgp4()`
- `SGP4_teme2aer()`: converts propagated `TEME` position to azimuth, elevation and range for a ground observer

## Workflow

The intended usage is:

```c
struct _sat sat = {0};
struct timeval t = {0};
double r[3] = {0};
double v[3] = {0};
double aer[3] = {0};
double ground_pos[3] = {lat_rad, lon_rad, alt_km};

gettimeofday(&t, NULL);

SGP4_read_tle(&sat, "iss.tle");
SGP4_prop(r, v, &sat, &t);
SGP4_teme2aer(aer, r, ground_pos, &t);
```

Internal chain:

1. TLE file -> `struct _sat`
2. `struct _sat.rec` -> initialized `SGP4` state
3. `struct timeval` -> minutes since TLE epoch
4. `sgp4()` -> `r`, `v` in `TEME`
5. `TEME` -> `ECEF`
6. `ECEF` + ground site -> `AER`

## Units

- `SGP4_prop()` returns position and velocity in `TEME`
- `r` is in kilometers
- `v` is in kilometers per second
- `SGP4_teme2aer()` returns azimuth in radians, elevation in radians, and range in kilometers
- `ground_pos` is expected as `{lat_rad, lon_rad, alt_km}`

The conversion from TLE text fields into the internal `ElsetRec` units follows Vallado's conventions. This includes the angle conversions to radians and the mean motion / derivative conversions required by `sgp4init()`.

## Credits

This project uses the C `SGP4` code provided by Anthony Holinch in:

- https://github.com/aholinch/sgp4/tree/master/src

The unit handling, internal field preparation for `ElsetRec`, and the coordinate-conversion flow are based on David Vallado's `SGP4` formulation and companion routines.

## License

This project is licensed under `GNU AGPL-3.0-or-later`.
See [LICENSE](/home/jacobo/hector_sgp4/sgp4-master/src/c/LICENSE).

## References

- Anthony Holinch `sgp4` source tree: https://github.com/aholinch/sgp4/tree/master/src
- Vallado / CelesTrak code package reference: https://celestrak.com/publications/AIAA/2006-6753/AIAA-2006-6753.zip
