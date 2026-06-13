#!/usr/bin/env bash

set -eu

output_file="${1:-iss.tle}"
catalog_id="${2:-25544}"

case "$output_file" in
    *.tle) ;;
    *) output_file="${output_file}.tle" ;;
esac

wget -O "$output_file" "https://celestrak.org/NORAD/elements/gp.php?CATNR=${catalog_id}&FORMAT=TLE"
