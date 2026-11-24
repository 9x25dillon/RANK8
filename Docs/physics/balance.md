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

## Findings for later work

- **Nobody is thrown forward.** Every fore-aft fall is backward. Going over
  the front happens when a bull brakes or drops its front end; the F0 policy
  never brakes hard, and its surge only pushes forward. A nose-dive / stall
  bull action would make the forward direction real.
- **Buck force makes rides easier.** Raising `max_buck_force_n` raised every
  archetype's qualify rate, because the bull spends longer airborne and the
  policy only applies torque while grounded. Difficulty should come from roll
  and yaw torque (or the policy) until the airborne phase is modelled.
- **Seed spread.** Bull seeds differ a lot in difficulty. Quick Ride and
  Challenge Trials will want curated or rated seeds rather than raw ones.
