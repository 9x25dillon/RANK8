# RANK8_STANDARD scoring v2

Explicitly **approximate simulation scoring** (design §3.2). It is not any real
organisation's judging and makes no claim to match one. Every number below is
measured from the simulation with `rank8_score_study` (Tools/score_study) and
locked by `rank8_scoring` (Tests/Unit/ScoringTests.cpp).

## Why v2

v1 compressed every qualified ride into 84–88 points:

- Rider marks were flat (45.5–46.5 for every skill level). *Control* fell with
  skill, but *composure* rewarded the biggest near-fall survived, so worse riders
  won it back. *Rhythm* only checked steering direction and sat at ~1.00 for all.
- Bull marks barely separated bulls (Iron Chute, Sidewinder and Tombstone all
  ~39). *Variety* saturated at ~0.94 for every bull and the map onto points was
  shallow.

Standings were decided almost entirely by ride count.

## Bull mark (0–50, half points)

Computed on every ride, including buck-offs, from the bull's own motion.

| Component | Weight | Measures |
|---|---|---|
| Kick | 0.30 | Pitch rate: front-end drop and hind-end snap (peak and mean) |
| Lift | 0.20 | Clearance above standing height (peak and mean) |
| Spin | 0.20 | Yaw and roll activity, plus direction reversals |
| Power | 0.20 | Body acceleration in g (peak and mean) |
| Variety | 0.10 | Distinct bucking actions; six for full marks (v1: four) |

`bull = 32 + (weighted − 0.33) × 16 / 0.29`, clamped to 0–50. The measured
weighted range runs from ~0.33 (Schoolmaster) to ~0.62 (the best Tombstone outs).

Measured means (200 seeds): Schoolmaster ~33, Iron Chute ~41, Sidewinder ~41–43,
Tombstone ~44, with ±3–4 per out.

## Rider mark (0–50, half points, qualified rides only)

| Component | Weight | Measures |
|---|---|---|
| Control | 0.40 | `1 − 2.2 × RMS(normalized lean/pitch excursion)` (v1: `1 − 0.85 × RMS`) |
| Composure | 0.20 | `1 − 5 × (share of ticks past 60% of a fall limit)`, plus 0.05 per clean save (≤ 3). A save goes from beyond 75% back inside 35% |
| Rhythm | 0.25 | Spurring on the beat (below) |
| Poise | 0.15 | Free-arm elevation (0.7) and grip headroom (0.3), unchanged from v1 |

`rider = 30 + 18 × weighted`, then **capped at bull + 2.5**: a rider can only
look as good as the bull lets him. The card flags a capped ride.

### Spurring: the beat

- **A landing (the beat):** either front hoof touches down after both were
  airborne for at least 3 ticks (25 ms). Bulls land roughly every 0.65 s, so a
  ride has about 7–12 beats.
- **A stroke:** leg squeeze engaged (`>= 0.6`), released below 0.3 for at least
  2 ticks, then driven back above 0.6 while the bull is bucking (initial clamping
  from 0 never fires a stroke). In play, *hold* Space / LT to squeeze and *re-tap*
  it to spur.
- **On the beat:** the stroke lands within 100 ms before (12 ticks at 120 Hz) or
  150 ms after (18 ticks at 120 Hz) a landing, with at most one on-beat credit per
  landing. Unresolved lead strokes thrown in the final 100 ms before the 8 s horn
  are backed out so post-horn landings do not dilute accuracy.
- **Rhythm** = `coverage × (0.4 + 0.6 × accuracy)`, where
  - coverage = on-beat strokes ÷ (half the landings), capped at 1 (so spurring
    every other landing earns full coverage);
  - accuracy = on-beat strokes ÷ all strokes (off-beat strokes dilute it).
Rhythm is worth up to 0.25 × 18 = **4.5 rider points**.

### The price of a spur (physics, `RiderControlParams::spur_*`)

A stroke swings the heels off the bull's sides and drives them back, so for
0.22 s the seat is open:

1. **No squeeze damping:** the legs are swinging, not clamping, whatever the trigger says.
2. **Heel drive:** for 0.10 s the torso is pushed further the way it is already
   pitching (35 N·m × severity). The core is unbraced.
3. **Spin throw:** the bull's yaw throws the open-seated rider outward (16 N·m per
   rad/s × severity), in the same sense as the dynamics' own yaw disturbance.

**Severity is 1× on the beat** and **3× mid-cycle**. "On the beat" is the scoring
window around an uncredited landing: within 18 ticks (150 ms) after the last one,
or within 12 ticks (100 ms) before the next one predicted from the bull's measured
landing period (one-sided lead, evaluated in exact ticks at 120 Hz). Mid-cycle the
bull is launching and kicking. A mid-cycle stroke shows **OPEN SEAT!** in the
live feed. If a rider is thrown or has rope grip overloaded within 0.5 s of a
stroke, the coaching tip names the stroke as the cause.

v1 of this mechanic had no price beyond a ~50 ms damping dip: spurring cost
0–4% of rides. Two tuning dead ends:
- adding the spin throw with the opposite sign to the dynamics' yaw disturbance
  made spurring *stabilizing* (a 200 ms human went from 34% to 54% qualify on
  Sidewinder);
- a hoof-height "safe phase" never triggered, because front hooves stay within
  2 cm of the dirt 99% of the time even when their contact flags flip.

Measured (200 seeds, qualify rate / mean qualified total; prior to the
tick-boundary and single-landing-cap fixes):

| Bull | Rider | No spurs | Accurate spurs, every landing | Sloppy spurs (±0.3 s) |
|---|---|---|---|---|
| Iron Chute | ace | 100% / 81.7 | 95% / 82.9 | 90% / 81.9 |
| Iron Chute | human 200 ms | 60% / 78.0 | 38% / 79.1 | — |
| Tombstone | ace | 92% / 83.8 | 81% / 85.1 | 68% / 83.7 |
| Tombstone | human 200 ms | 34% / 78.3 | 19% / 77.7 | — |

Spurring is a gamble that pays only with good balance *and* good timing. A
200 ms human loses rides and gains nothing on Tombstone. Event Night ranks by
qualified rides first, so spurring is a choice: grinders protect their ride count,
gunslingers chase points. The default field has a two-way title race between Colt
Varner (grinder) and Rafael Ibarra (gunslinger, best hands in the field), each
winning ~48% of events.

Qualified totals span roughly 60–95 across skill levels, bulls, and spurring
(re-run `rank8_score_study` to refresh the measured 200-seed table after scoring
or physics edits).

## Judge's card and coaching

`RideEvaluationResult::breakdown` carries every component, the spur counts, edge
share, saves, the cap flag and the live projected rider mark (filled every step,
so the HUD can show running marks mid-ride). `R8RulesEvaluator::CoachingTip`
turns the card into one plain-language line aimed at whichever component cost
the most points, or the fall direction on a buck-off (design §2.4: measured
facts only).

## Live moment feed

`R8RideSimulation::Moments()` lists the ride's beats in time order for the HUD
ticker:
- the bull's moves (SPINS LEFT/RIGHT, NOSE-DIVE, HIND KICK, DIRECTION CHANGE);
- BIG KICK and AIRBORNE when the bull comes within 10% of its biggest effort so far;
- spur results;
- slip warnings at 60% of a fall limit;
- saves and the horn.

That is about 8 callouts per ride before spurs, and 14+ with them. The feed is
presentation only and never affects the score.
