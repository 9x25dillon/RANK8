"""Summarize a completed graphics profile without loading Unreal."""
from pathlib import Path
import json
import sys


def main():
    default = Path(__file__).resolve().parents[2] / "Saved/Profiling/Graphics/frame-times.json"
    source = Path(sys.argv[1]) if len(sys.argv) > 1 else default
    report = json.loads(source.read_text(encoding="utf-8"))
    if report["status"] != "complete":
        raise SystemExit("Incomplete profile: " + str(report.get("error")))
    for result in report["results"]:
        samples = result["raw_samples"]
        ticks = sum(row["tick_delta"] for row in samples)
        simulated = sum(row["sim_seconds_delta"] for row in samples)
        summary = {key: value for key, value in result.items() if key != "raw_samples"}
        summary["ticks_per_simulated_second"] = ticks / simulated
        summary["ticks_per_wall_second"] = ticks / result["sample_seconds"]
        print(json.dumps(summary, sort_keys=True))


if __name__ == "__main__":
    main()
