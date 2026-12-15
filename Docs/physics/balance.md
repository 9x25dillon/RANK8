# F0 balance targets and tuning log

Balance is measured, not eyeballed. `rank8_balance_sweep` rides scripted
rider archetypes against many bull seeds through the same
`R8::Sim::R8RideSimulation` the game runs, and `rank8_balance_sweep --check`
(CTest `rank8_balance_targets`) fails if the targets below stop holding.

```
cmake -S Tests/Unit -B build/tests -G Ninja && cmake --build build/tests
build/tests/rank8_balance_sweep 200                      # current numbers
build/tests/rank8_balance_sweep 200 kp=230 squeeze=20    # try a change without editing source
```

Overrides are separate arguments (in zsh, expand a variable with `${=cfg}`).

## Rider archetypes

| Archetype | Behaviour |
|---|---|
| none | No input at all |
| squeeze_only | Holds full leg squeeze, never steers |
| ace | Counter-steers lean and pitch on angle and rate (gains 4.0 / 1.0), squeezes, instant reaction |
| expert | Same with gains 2.0 / 0.3 |
| expert_no_legs | Expert without leg squeeze |
| human_200ms | Expert acting on what it saw 0.20 s ago |
| slow_350ms | Expert acting on what it saw 0.35 s ago |

These are reference riders, not a model of real players. They make "is this
too easy?" a number that can be compared before and after a change.

## Targets

- Degenerate play does not win: none and squeeze_only qualify on at most 2% of seeds.
- The skill ceiling is reachable: ace qualifies on at least 95%.
- Skill is rewarded: expert at least 75%, and ace > expert > human_200ms > slow_350ms > squeeze_only.
- Leg squeeze helps but does not carry: expert beats expert_no_legs.

## 2026-11-24 pass (200 seeds)

| Rider | Before | After |
|---|---|---|
| none | 16% | 4% |
| squeeze_only | 49% | 8% |
| ace | 100% | 100% |
| expert | 100% | 82% |
| expert_no_legs | 94% | 69% |
| human_200ms | 92% | 52% |
| slow_350ms | 64% | 26% |

Changes, both in `R8::Rider::RiderControlParams`:

- `lean_kp_nm_per_rad` 320 → 210. The old posture stiffness exceeded the
  torso's gravity gradient (m·g·h ≈ 281 N·m/rad), so neutral input quietly
  balanced the rider: a hidden recovery, which the design forbids. Below it,
  a passive rider topples and staying on takes active counter-lean.
- `leg_squeeze_damping_bonus` 35 → 15. Squeeze alone used to qualify about
  half of all seeds.

The bull was left unchanged. Golden runs were regenerated: qualify and hand
release are unchanged; immediate slip moved 0.742 → 0.833 s and late slip
7.300 → 7.217 s. A no-input ride now ends at 3.050 s (was 3.117 s).

## 2026-11-24 fore-aft pass (200 seeds)

F0 now has a second rider pendulum: torso pitch (+ = toward the bull's head),
steered by `pelvis_fore_aft` (W/S, left stick Y) through a PD controller
mirroring the lateral one (210 N·m/rad, below the gravity gradient). It is
disturbed by the bull's forward surge, its pitch acceleration, and a share
(`pitch_vertical_coupling`, 0.35) of its vertical acceleration that the hips
and legs do not absorb. Past ±1.0 rad (57°) the rider is down. Sitting back
loads the riding hand. All couplings and limits are tuning assumptions in
`RiderBodyParams`.

| Rider | Lateral only | With fore-aft |
|---|---|---|
| none | 4% | 0% |
| squeeze_only | 8% | 0% |
| ace / expert / human_200ms / slow_350ms | 100 / 82 / 52 / 26% | unchanged |

This closes the straight-bucker hole: a passive rider is now thrown off the
back. Scripted riders that steer fore-aft at even half effort never fall that
way; at a fifth of the effort, backward falls appear (51 of 200 for the
expert). Golden runs gained pitch checkpoints and a `fore_aft_slip` scenario
(balances sideways, ignores fore-aft: thrown back at 3.483 s); the other
scenarios' outcomes did not change. A no-input ride now ends at 2.892 s.

Raising the couplings (vertical up to 0.8, pitch-acceleration up to 2.5×,
bull pitch torque up to 4000 N·m) barely moved the steering riders, so
fore-aft is currently a "must attend to it" axis rather than a second skill
test. Scripted riders steer both axes perfectly in parallel; a human working
two stick axes at once will feel it more than these numbers show.

## 2026-11-24 nose-dive bull action (200 seeds)

`BullActionKind::NoseDive` fills a 1.5 s phase: a sustained forward lunge
(0.9 s, `nose_dive_surge_share` 0.4 of max buck force, still hopping), then a
plant: the bull brakes and its front end drops. The brake is capped three
ways: dirt friction (μ·m·g), `nose_dive_max_brake_decel_mps2` (6 m/s²), and
the speed the bull actually has (it stops, it never shoves itself backward).
The policy now receives the bull's forward speed for that. Nose-dives replace
`nose_dive_share` (35%) of buck phases through a separate seeded draw, so
spins and recoveries on every seed are unchanged.

| Rider | Before | After | Thrown back / forward |
|---|---|---|---|
| ace / expert | 100 / 82% | 100 / 82% | 0 / 0 |
| human_200ms | 50% | 46% | 14 / 0 |
| slow_350ms | 25% | 17% | 35 / 2 |
| forward_200ms (new: camps forward over the rope) | 52% | 18% | 0 / 86 |

The lunge throws late riders back; the plant throws riders who sit too far
forward over the bull's head. Good riders are untouched. At a lunge share of
0.5 the action starts beating the expert (72%), so 0.4 was chosen. The
balance check now also requires `forward_200ms` to be thrown forward at least
5 times, so forward falls cannot silently disappear again.

New golden `nose_dive_over_front` (seed 6): the forward-camping rider goes
over the front at 5.975 s, and the check requires the bull to be mid-nose-dive
at that tick. Seed 1, the game's default bull, never draws a nose-dive, so
its goldens were unchanged byte for byte. In the Ride Lab use the console
command `R8Seed 6` to meet one.

The first version used an oscillating surge/brake and showed why the shape
matters: its own brake was weak (the bull barely moved) and the forward falls
it caused came from the next phase cutting it off mid-lunge, with dirt drag
doing the stopping. Ending the action on its own plant fixed that.

## 2026-11-24 F1 coupled upgrade (stateful FSM, 4-hoof contact, μ·N drag, free-arm & roster)

- **Isotropic Coulomb drag (`||F_drag_xy|| <= μ·N`):** `R8Dynamics.cpp` now clamps horizontal dirt drag strictly by `μ · N` rather than `μ · (N + m·g)`, removing over-friction deceleration on flat/grazing contacts and diagonal √2 friction inflation; `nose_dive_surge_share` was calibrated `0.40 -> 0.33` to match the true friction budget.
- **Stateful Bull Policy FSM (`R8BullPolicy`, design §6.2):** Replaced fixed 1.5 s phase chopping with explicit states (`ChuteHold`, `Release`, `AcquireFooting`, `BuckCycle`, `Kick`, `SpinLeft`, `SpinRight`, `Reverse`, `NoseDive`, `Recovery`, `WindDown`), minimum/maximum dwell windows, and `is_grounded` exit gates so neither jumps nor nose-dive lunges are chopped mid-air.
- **Four-hoof load distribution & free-arm counterbalance (`R8-016`, `R8-020`):** Root ground reaction force partitions across FL/FR/RL/RR hooves by pitch and roll attitude with per-hoof slip speed; active `torso_extension` free-arm sweeps transfer reaction torque (zero passive damping at rest), while dropping the free arm into the hide for `>= 3` ticks (`25 ms`) triggers `FreeHandContact` disqualification (`R8-T004`/`R8-T005`).
- **Measured 200-seed sweep (`TestBull_01` / `Iron Chute`, verified 2026-11-24):**

| Rider | Qualify | Mean time | Sideways | Forward | Back |
|---|---|---|---|---|---|
| none | 0% | 1.94 s | 77 | 0 | 123 |
| squeeze_only | 0% | 2.30 s | 84 | 0 | 116 |
| ace | 100% | 8.00 s | 1 | 0 | 0 |
| expert | 88% | 7.68 s | 23 | 0 | 0 |
| expert_no_legs | 78% | 7.28 s | 44 | 0 | 0 |
| human_200ms | 60% | 6.54 s | 80 | 0 | 0 |
| slow_350ms | 31% | 5.11 s | 130 | 2 | 6 |
| forward_200ms | 21% | 4.77 s | 63 | 95 | 0 |

- **Bull roster sweeps:** `rank8_balance_sweep 200 bull=PracticeBull_00` (`Schoolmaster`), `bull=TestBull_01` (`Iron Chute`), `bull=Sidewinder_02` (`Sidewinder`), and `bull=Tombstone_03` (`Tombstone`) can be compared directly from `Data/`.

## Findings for later work

- **Dirt drag can exceed friction.** The dynamics clamp horizontal drag to
  μ·(N + m·g) rather than μ·N, so a bull stopping from a lunge can decelerate
  harder than friction allows. Worth fixing in the dynamics, then re-running
  the sweep (it will shift every number above).
- **Phase chopping.** The policy switches action every 1.5 s regardless of
  what the bull is doing. The design's state machine (entry/exit conditions,
  dwell times) would remove artefacts like the one above.
- **Buck force makes rides easier.** Raising `max_buck_force_n` raised every
  archetype's qualify rate, because the bull spends longer airborne and the
  policy only applies torque while grounded. Difficulty should come from roll
  and yaw torque (or the policy) until the airborne phase is modelled.
- **Seed spread.** Bull seeds differ a lot in difficulty. Quick Ride and
  Challenge Trials will want curated or rated seeds rather than raw ones.
