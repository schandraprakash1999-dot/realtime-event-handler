#!/usr/bin/env python3
"""
Calculate latency statistics from one or more event-handler results CSV files.

Usage:
    python3 calculate_latency.py results.csv
    python3 calculate_latency.py fifo-results.csv other-results.csv
    python3 calculate_latency.py measurements/data/*.csv

The CSV must contain a reaction_latency_ns column.
Latency is reported in microseconds (us).
Percentiles use linear interpolation (the same default method as NumPy).
"""

import argparse
import csv
import math
import sys
from pathlib import Path


def percentile(values, percent):
    """Calculate a linearly interpolated percentile."""
    ordered = sorted(values)
    if not ordered:
        raise ValueError("No latency values found")
    if len(ordered) == 1:
        return ordered[0]

    position = (len(ordered) - 1) * (percent / 100.0)
    lower = math.floor(position)
    upper = math.ceil(position)

    if lower == upper:
        return ordered[lower]

    fraction = position - lower
    return ordered[lower] + (ordered[upper] - ordered[lower]) * fraction


def read_latencies(csv_path):
    latencies_us = []

    with csv_path.open("r", newline="", encoding="utf-8-sig") as file:
        reader = csv.DictReader(file)

        if not reader.fieldnames or "reaction_latency_ns" not in reader.fieldnames:
            raise ValueError(
                "CSV is missing the required 'reaction_latency_ns' column"
            )

        for line_number, row in enumerate(reader, start=2):
            raw_value = row.get("reaction_latency_ns", "")
            if raw_value is None or not raw_value.strip():
                continue

            try:
                # The source CSV stores latency in nanoseconds.
                latency_us = float(raw_value) / 1000.0
            except ValueError:
                raise ValueError(
                    f"invalid reaction_latency_ns value on line {line_number}: "
                    f"{raw_value!r}"
                )

            if not math.isfinite(latency_us) or latency_us < 0:
                raise ValueError(
                    f"invalid negative or non-finite latency on line {line_number}"
                )

            latencies_us.append(latency_us)

    if not latencies_us:
        raise ValueError("CSV contains no latency measurements")

    return latencies_us


def main():
    parser = argparse.ArgumentParser(
        description="Calculate mean, median, p95, p99, minimum and maximum latency."
    )
    parser.add_argument(
        "csv_files",
        nargs="+",
        type=Path,
        help="One or more results CSV files",
    )
    args = parser.parse_args()

    print(
        f"{'File':40} {'Events':>8} {'Mean':>11} {'Median':>11} "
        f"{'P95':>11} {'P99':>11} {'Min':>11} {'Max':>11}"
    )
    print("-" * 119)

    had_error = False

    for csv_path in args.csv_files:
        try:
            values = read_latencies(csv_path)
            mean = sum(values) / len(values)
            median = percentile(values, 50)
            p95 = percentile(values, 95)
            p99 = percentile(values, 99)
            minimum = min(values)
            maximum = max(values)

            print(
                f"{str(csv_path)[:40]:40} {len(values):8d} "
                f"{mean:11.3f} {median:11.3f} {p95:11.3f} "
                f"{p99:11.3f} {minimum:11.3f} {maximum:11.3f}"
            )
        except (OSError, ValueError, csv.Error) as error:
            had_error = True
            print(f"{csv_path}: ERROR: {error}", file=sys.stderr)

    print("\nAll latency values are in microseconds (us).")
    if had_error:
        return 1
    return 0


if __name__ == "__main__":
    raise SystemExit(main())

