#!/usr/bin/env python3
"""Validate RANK//8 JSON data profiles (SI ranges and required schema fields)."""

from __future__ import annotations

import json
import sys
from pathlib import Path

DATA_ROOT = Path(__file__).resolve().parents[2] / "Data"


def _check_positive(data: dict, key: str, path: Path, errors: list[str]) -> None:
    val = data.get(key)
    if not isinstance(val, (int, float)) or val <= 0:
        errors.append(f"{path}: '{key}' must be a positive number (got {val!r})")


def validate_file(path: Path) -> list[str]:
    errors: list[str] = []
    try:
        data = json.loads(path.read_text(encoding="utf-8"))
    except Exception as exc:  # noqa: BLE001
        return [f"{path}: invalid JSON ({exc})"]

    if data.get("schema_version") != 1:
        errors.append(f"{path}: 'schema_version' must be 1")

    ptype = data.get("profile_type")
    if ptype == "bull":
        for key in ("mass_kg", "max_buck_force_n", "max_pitch_torque_nm", "max_roll_torque_nm", "max_yaw_torque_nm", "buck_frequency_hz"):
            _check_positive(data, key, path, errors)
        if data.get("turn_preference") not in ("balanced", "left", "right"):
            errors.append(f"{path}: 'turn_preference' must be balanced|left|right")
        skill = data.get("recovery_skill")
        if not isinstance(skill, (int, float)) or not (0.0 <= skill <= 1.0):
            errors.append(f"{path}: 'recovery_skill' must be in [0, 1]")
    elif ptype == "rider":
        for key in (
            "torso_mass_kg",
            "torso_com_height_m",
            "torso_inertia_kg_m2",
            "lean_kp_nm_per_rad",
            "max_lean_torque_nm",
            "max_grip_capacity_n",
            "fall_angle_rad",
        ):
            _check_positive(data, key, path, errors)
    elif ptype == "ruleset":
        for key in ("simulation_hz", "qualification_duration_s"):
            _check_positive(data, key, path, errors)
    elif ptype == "calibration":
        for key in ("bull_standing_height_m", "normal_stiffness_n_per_m", "normal_damping_n_s_per_m", "horizontal_friction_coeff"):
            _check_positive(data, key, path, errors)
    else:
        errors.append(f"{path}: unknown or missing 'profile_type' ({ptype!r})")

    return errors


def main() -> int:
    json_files = sorted(DATA_ROOT.rglob("*.json"))
    if not json_files:
        print(f"No JSON profiles found under {DATA_ROOT}", file=sys.stderr)
        return 1

    all_errors: list[str] = []
    for path in json_files:
        all_errors.extend(validate_file(path))

    if all_errors:
        for err in all_errors:
            print(f"ERROR: {err}", file=sys.stderr)
        return 1

    print(f"OK: validated {len(json_files)} RANK//8 profile(s) under {DATA_ROOT}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
