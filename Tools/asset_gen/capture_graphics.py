"""Capture the same seed and camera positions before and after a visual pass."""
from pathlib import Path
import re
import time

import unreal

match = re.search(r"(?:^|\s)-R8CaptureLabel=([A-Za-z0-9_-]+)", unreal.SystemLibrary.get_command_line())
LABEL = match.group(1) if match else "capture"
EVENT_NIGHT = bool(re.search(r"(?:^|\s)-R8CaptureEventNight(?:\s|$)", unreal.SystemLibrary.get_command_line()))
OUT = Path(unreal.Paths.project_saved_dir()).resolve() / "Screenshots" / "Graphics" / LABEL
OUT.mkdir(parents=True, exist_ok=True)
started = time.monotonic()
stage = 0
camera = 0
deadline = 0.0
world = None
pawn = None
handle = None
names = ("chase", "broadcast", "rider_pov", "orbit")
session = None


def hold_rope():
    # Unreal resolves the active local player's subsystem for these commands.
    command("Input.+action IA_R8_Grip 1.0")
    command("Input.+action IA_R8_LegSqueeze 0.6")



def command(text):
    unreal.SystemLibrary.execute_console_command(world, text)


def tick(delta):
    global stage, camera, deadline, world, pawn, session
    try:
        now = time.monotonic()
        if now - started > 180.0:
            unreal.log_error("R8_CAPTURE: timed out")
            unreal.unregister_slate_post_tick_callback(handle)
            command("quit")
            return
        if stage == 0:
            pawn = next((actor for actor in unreal.ObjectIterator(unreal.R8RiderCharacter)
                         if "PersistentLevel" in actor.get_path_name()), None)
            if not pawn:
                return
            world = pawn  # Runtime actor supplies WorldContextObject in standalone -game.
            command("r.VSync 0")
            command("t.MaxFPS 0")
            session = unreal.GameplayStatics.get_game_mode(world).get_ride_session()
            if EVENT_NIGHT:
                for _ in range(3):
                    if "EVENT NIGHT" in session.get_experience_banner_text().upper():
                        break
                    command("R8Mode")
                if "EVENT NIGHT" not in session.get_experience_banner_text().upper():
                    raise RuntimeError("Could not enter Event Night")
                unreal.log("R8_CAPTURE: " + session.get_experience_banner_text())
            else:
                command("showhud")
                command("R8Seed 6")
            hold_rope()
            deadline = now + 8.0
            stage = 1
            unreal.log("R8_CAPTURE: ready")
        elif now < deadline:
            return
        elif stage == 1:
            path = OUT / (names[camera] + "_chute.png")
            command('HighResShot 1600x900 filename="' + str(path) + '"')
            deadline = now + 0.75
            stage = 2
        elif stage == 2:
            held = pawn.get_input_sampler().get_sampled_input()
            if held.grip_request < 0.99 or abs(held.leg_squeeze - 0.6) > 0.01:
                raise RuntimeError("Held input unavailable: grip=" + str(held.grip_request)
                                   + " squeeze=" + str(held.leg_squeeze))
            if EVENT_NIGHT and not session.can_start_ride():
                raise RuntimeError("Event Night not ready to start ride")
            command("R8Ready")
            deadline = now + (0.55 if EVENT_NIGHT else 1.05)
            stage = 3
        elif stage == 3:
            if not session.is_session_active():
                raise RuntimeError("Ride ended before capture: " + session.get_last_diagnosis())
            unreal.log("R8_CAPTURE: active ride tick=" + str(session.get_current_tick()))
            path = OUT / (names[camera] + "_ride.png")
            command('HighResShot 1600x900 filename="' + str(path) + '"')
            deadline = now + 1.0
            stage = 4
        elif stage == 4:
            camera += 1
            if camera == len(names):
                unreal.log("R8_CAPTURE: complete " + str(OUT))
                unreal.unregister_slate_post_tick_callback(handle)
                command("quit")
                return
            command("R8Reset")
            if EVENT_NIGHT:
                for _ in range(6):
                    if session.can_start_ride():
                        break
                    session.prepare_next_mode_attempt()
                    command("R8Reset")
                if not session.can_start_ride():
                    raise RuntimeError("Event Night could not advance to a rideable chute state")
            else:
                command("R8Seed 6")
            pawn.cycle_camera_mode()
            deadline = now + 3.0
            stage = 1
    except Exception as error:
        unreal.log_error("R8_CAPTURE: " + repr(error))
        unreal.unregister_slate_post_tick_callback(handle)
        if world:
            command("quit")


handle = unreal.register_slate_post_tick_callback(tick)
unreal.log("R8_CAPTURE: registered")
