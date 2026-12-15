#!/usr/bin/env python3
"""RANK//8 Telemetry CSV Inspector & ASCII Ride Trace (Tools/telemetry_viewer).

Reads exported Saved/Telemetry/*.csv files and prints:
  - Peak lateral lean, fore-aft pitch, free-arm poise, and grip load
  - Bull action timeline (dwell intervals and hoof contact % per phase)
  - Compact terminal sparkline of rider lean & fore-aft pitch over time
"""

from __future__ import annotations

import csv
import math
import sys
from pathlib import Path


def _bar(val: float, limit: float, width: int = 24) -> str:
    mid = width // 2
    norm = max(-1.0, min(1.0, val / max(1e-6, limit)))
    pos = int(round((norm + 1.0) * 0.5 * (width - 1)))
    chars = ["·"] * width
    chars[mid] = "│"
    chars[pos] = "●"
    return "".join(chars)


def inspect_csv(path: Path) -> int:
    if not path.is_file():
        print(f"ERROR: file not found: {path}", file=sys.stderr)
        return 1

    with path.open("r", encoding="utf-8") as fh:
        rows = list(csv.DictReader(fh))

    if not rows:
        print(f"{path.name}: empty telemetry log")
        return 0

    duration_s = float(rows[-1]["sim_time_s"])
    max_lean_deg = max(abs(math.degrees(float(r["rider_lean_rad"]))) for r in rows)
    max_pitch_deg = max(abs(math.degrees(float(r.get("rider_pitch_rad", 0.0)))) for r in rows)
    max_grip_n = max(float(r.get("grip_load_n", 0.0)) for r in rows)
    hand_ok = rows[-1].get("hand_attached", "1") == "1"

    print(f"=== RANK//8 Ride Telemetry: {path.name} ===")
    print(f"Samples     : {len(rows)} ticks ({duration_s:.3f} s)")
    print(f"Peak Lean   : {max_lean_deg:5.1f} deg  (limit 65.9 deg)")
    print(f"Peak Pitch  : {max_pitch_deg:5.1f} deg  (limit 57.3 deg)")
    print(f"Peak Grip   : {max_grip_n:5.0f} N")
    print(f"Hand at end : {'ATTACHED' if hand_ok else 'RELEASED'}")

    # Summarize contiguous bull action segments.
    if "bull_action" in rows[0]:
        print("\n--- Bull Policy Timeline ---")
        seg_start = float(rows[0]["sim_time_s"])
        cur_act = rows[0]["bull_action"]
        airborne_ticks = 0
        seg_ticks = 0
        for r in rows:
            act = r["bull_action"]
            if act != cur_act:
                t_now = float(r["sim_time_s"])
                air_pct = 100.0 * airborne_ticks / max(1, seg_ticks)
                print(f"  {seg_start:5.2f}s .. {t_now:5.2f}s  ({t_now - seg_start:4.2f}s)  {cur_act:<16} airborne {air_pct:4.0f}%")
                seg_start = t_now
                cur_act = act
                airborne_ticks = 0
                seg_ticks = 0
            seg_ticks += 1
            if int(r.get("hoof_contacts", 4)) == 0:
                airborne_ticks += 1
        air_pct = 100.0 * airborne_ticks / max(1, seg_ticks)
        print(f"  {seg_start:5.2f}s .. {duration_s:5.2f}s  ({duration_s - seg_start:4.2f}s)  {cur_act:<16} airborne {air_pct:4.0f}%")

    print("\n--- Balance Trace (every ~0.25 s) ---")
    print("   time    lean [-66..+66 deg]         pitch [-57..+57 deg]        action")
    stride = max(1, len(rows) // 32)
    for idx in range(0, len(rows), stride):
        r = rows[idx]
        t = float(r["sim_time_s"])
        lean = float(r["rider_lean_rad"])
        pitch = float(r.get("rider_pitch_rad", 0.0))
        act = r.get("bull_action", "-")
        print(f"  {t:5.2f}s  [{_bar(lean, 1.15)}]  [{_bar(pitch, 1.00)}]  {act}")

    return 0


def main() -> int:
    if len(sys.argv) < 2:
        saved_dir = Path(__file__).resolve().parents[2] / "Saved" / "Telemetry"
        csvs = sorted(saved_dir.glob("*.csv")) if saved_dir.is_dir() else []
        if not csvs:
            print("Usage: analyze_ride.py <Saved/Telemetry/ride_*.csv>", file=sys.stderr)
            return 1
        return inspect_csv(csvs[-1])
    return inspect_csv(Path(sys.argv[1]))


if __name__ == "__main__":
    raise SystemExit(main())
