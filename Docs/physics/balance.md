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
| ace | Counter-leans on lean angle and rate (gains 4.0 / 1.0), squeezes, instant reaction |
| expert | Same with gains 2.0 / 0.3 |
| expert_no_legs | Expert without leg squeeze |
| human_200ms | Expert acting on what it saw 0.20 s ago |
| slow_350ms | Expert acting on what it saw 0.35 s ago |

These are reference riders, not a model of real players. They make "is this
too easy?" a number that can be compared before and after a change.

## Targets

- Degenerate play does not win: none and squeeze_only qualify on at most 10% of seeds.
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

## Findings for later work

- **Straight buckers.** The remaining 4–8% of degenerate wins are seeds where
  the bull mostly bucks and rarely spins. F0's rider can only fall sideways;
  bucking pitch never throws the rider forward or back. Fix by adding a
  fore-aft balance mode (R8-018), not by tuning.
- **Buck force makes rides easier.** Raising `max_buck_force_n` raised every
  archetype's qualify rate, because the bull spends longer airborne and the
  policy only applies torque while grounded. Difficulty should come from roll
  and yaw torque (or the policy) until the airborne phase is modelled.
- **Seed spread.** Bull seeds differ a lot in difficulty. Quick Ride and
  Challenge Trials will want curated or rated seeds rather than raw ones.
