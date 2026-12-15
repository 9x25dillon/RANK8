"""Profile live ride frame intervals; run with Unreal's 'py' console command.

Writes raw samples and summaries under this worktree's Saved/Profiling/Graphics.
No screenshots, gameplay tuning, frame caps, or simulation-rate changes.
"""
from pathlib import Path
import json
import math
import time

import unreal

OUT = Path(unreal.Paths.project_saved_dir()).resolve() / "Profiling" / "Graphics"
OUT.mkdir(parents=True, exist_ok=True)
TIERS = ("Low", "Medium", "High", "Epic")
SEEDS = (17, 23, 41)
MEASURE_SECONDS = 10.0


class RideProfile:
    def __init__(self):
        self.started = time.perf_counter()
        self.deadline = 0.0
        self.state = "find"
        self.tier = 0
        self.round = 0
        self.pawn = None
        self.session = None
        self.previous = None
        self.samples = []
        self.seconds = 0.0
        self.results = []
        self.handle = None
        self.tier_started = self.started

    def command(self, text):
        unreal.SystemLibrary.execute_console_command(self.pawn, text)

    def hold_inputs(self):
        # Resolve the active local player through Unreal's input console commands.
        self.command("Input.+action IA_R8_Grip 1.0")
        self.command("Input.+action IA_R8_LegSqueeze 0.6")

    def change_tier(self, now):
        self.command("R8Reset")
        self.command("Scalability " + str(self.tier))
        self.command("r.ScreenPercentage 100")
        self.samples = []
        self.seconds = 0.0
        self.previous = None
        self.round = 0
        self.tier_started = now
        self.deadline = now + 6.0
        self.state = "warm"
        unreal.log("R8_PROFILE: warming " + TIERS[self.tier])

    def prepare_ride(self, now):
        seed = SEEDS[self.round % len(SEEDS)]
        self.round += 1
        self.command("R8Seed " + str(seed))
        self.previous = None
        self.deadline = now + 0.2
        self.state = "ready"

    def finish_tier(self, now):
        ordered = sorted(row["frame_ms"] for row in self.samples)
        def percentile(fraction):
            return ordered[max(0, math.ceil(len(ordered) * fraction) - 1)]
        target_hz = self.session.get_editor_property("target_simulation_hz")
        if target_hz != 120:
            raise RuntimeError("Unexpected simulation target: " + str(target_hz))
        shadow_tier = unreal.SystemLibrary.get_console_variable_int_value("sg.ShadowQuality")
        effects_tier = unreal.SystemLibrary.get_console_variable_int_value("sg.EffectsQuality")
        screen_percentage = unreal.SystemLibrary.get_console_variable_float_value("r.ScreenPercentage")
        if shadow_tier != self.tier or effects_tier != self.tier or abs(screen_percentage - 100.0) > 0.1:
            raise RuntimeError("Requested graphics tier/resolution was not applied")
        result = {
            "quality": TIERS[self.tier], "quality_index": self.tier,
            "samples": len(ordered), "sample_seconds": self.seconds,
            "p50_ms": percentile(0.50), "p95_ms": percentile(0.95),
            "target_simulation_hz": target_hz, "screen_percentage": screen_percentage,
            "shadow_tier": shadow_tier, "effects_tier": effects_tier,
            "volumetric_fog": unreal.SystemLibrary.get_console_variable_int_value("r.VolumetricFog"),
            "ssr_quality": unreal.SystemLibrary.get_console_variable_int_value("r.SSR.Quality"),
            "rounds": self.round, "raw_samples": self.samples,
        }
        self.results.append(result)
        unreal.log("R8_PROFILE: " + json.dumps({k: v for k, v in result.items() if k != "raw_samples"}))
        self.tier += 1
        if self.tier == len(TIERS):
            self.finish("complete")
        else:
            self.change_tier(now)

    def finish(self, status, error=None):
        report = {
            "status": status, "error": error,
            "measurement": "Slate post-tick wall-clock frame intervals, including Python overhead; not GPU-only timing",
            "resolution": [1600, 900], "camera": "Broadcast",
            "input": {"grip": 1.0, "leg_squeeze": 0.6, "balance": "neutral", "assist": "none"},
            "seeds": SEEDS, "seconds_per_tier": MEASURE_SECONDS,
            "warmup_seconds_per_tier": 6.0,
            "excluded": "screenshots, quality changes, ride resets, first 0.2 seconds of each ride and completed rides",
            "results": self.results,
        }
        destination = OUT / "frame-times.json"
        destination.write_text(json.dumps(report, indent=2) + "\n", encoding="utf-8")
        unreal.log("R8_PROFILE: " + status + " " + str(destination))
        unreal.unregister_slate_post_tick_callback(self.handle)
        if self.pawn:
            self.command("quit")

    def tick(self, delta):
        try:
            now = time.perf_counter()
            if now - self.started > 360.0:
                raise RuntimeError("Profile timed out")
            if self.state == "find":
                self.pawn = next((obj for obj in unreal.ObjectIterator(unreal.R8RiderCharacter)
                                  if "PersistentLevel" in obj.get_path_name()), None)
                if not self.pawn:
                    return
                self.session = unreal.GameplayStatics.get_game_mode(self.pawn).get_ride_session()
                self.hold_inputs()
                self.pawn.cycle_camera_mode()  # Fresh process starts in Chase.
                self.command("showhud")
                self.command("r.VSync 0")
                self.command("t.MaxFPS 0")
                self.change_tier(now)
            elif self.state == "warm":
                if now >= self.deadline:
                    self.prepare_ride(now)
            elif self.state == "ready":
                if now >= self.deadline:
                    held = self.pawn.get_input_sampler().get_sampled_input()
                    if held.grip_request < 0.99 or abs(held.leg_squeeze - 0.6) > 0.01:
                        raise RuntimeError("Requested held input was not applied")
                    self.command("R8Ready")
                    self.state = "ride"
            elif self.state == "ride":
                if now - self.tier_started > 75.0:
                    raise RuntimeError("Not enough live ride time in " + TIERS[self.tier])
                if not self.session.is_session_active():
                    self.prepare_ride(now)
                    return
                sim_time = self.session.get_simulated_time_seconds()
                sim_tick = self.session.get_current_tick()
                if sim_time < 0.2:
                    self.previous = None
                    return
                if self.previous is not None:
                    previous_time, previous_tick, previous_sim = self.previous
                    interval = now - previous_time
                    self.samples.append({
                        "frame_ms": interval * 1000.0,
                        "tick_delta": sim_tick - previous_tick,
                        "sim_seconds_delta": sim_time - previous_sim,
                    })
                    self.seconds += interval
                self.previous = (now, sim_tick, sim_time)
                if self.seconds >= MEASURE_SECONDS:
                    self.finish_tier(now)
        except Exception as error:
            unreal.log_error("R8_PROFILE: " + repr(error))
            self.finish("failed", repr(error))


profile = RideProfile()
profile.handle = unreal.register_slate_post_tick_callback(profile.tick)
unreal.log("R8_PROFILE: registered")
