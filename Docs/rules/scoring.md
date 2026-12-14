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
- **A stroke:** leg squeeze released below 0.3 for at least 2 ticks, then driven
  back above 0.6, while the bull is bucking. In play, *hold* Space / LT to squeeze
  and *re-tap* it to spur.
- **On the beat:** the stroke lands within 100 ms before or 150 ms after a
  landing.
- **Rhythm** = `coverage × (0.4 + 0.6 × accuracy)`, where
  - coverage = on-beat strokes ÷ (half the landings), capped at 1 (so spurring
    every other landing earns full coverage);
  - accuracy = on-beat strokes ÷ all strokes (off-beat strokes dilute it).
- **The risk is physical, not scripted:** releasing the squeeze drops seat
  damping, the same physics as always. Measured cost is small (0–4% qualify
  rate), so spurring is mostly reward today. That is a tuning question left open.

Rhythm is worth up to 0.25 × 18 = **4.5 rider points**.

## Results (scripted riders, 100 seeds each)

| Bull | Rider | Qualify | Qualified total |
|---|---|---|---|
| Iron Chute | ace (no spurs) | 99% | 82.2 ± 4.7 |
| Iron Chute | ace, spurs every landing | 99% | 84.1 ± 5.8 (max 92) |
| Iron Chute | slow (350 ms) | 33% | 75.5 ± 4.8 |
| Tombstone | ace (no spurs) | 90% | 84.3 ± 4.9 |
| Tombstone | ace, spurs every landing | 90% | 86.5 ± 6.0 (max 94.5) |
| Tombstone | slow (350 ms) | 20% | 76.0 ± 4.7 |

Qualified totals now span roughly 60–95. Skill, the bull and spurring all show.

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
