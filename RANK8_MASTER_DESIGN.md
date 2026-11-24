# RANK//8 — The Bull Riding Simulator

> **Eight seconds. Every movement matters.**  
> **Technical project ID:** `RANK8`  
> **Document:** Game Design Document + Technical Design Specification + Production Roadmap  
> **Version:** `0.1.0` (foundational architecture; not yet implemented)  
> **Date:** 2026-11-22  
> **Status:** Proposed / preproduction  
> **Primary platforms:** PC (Linux development, Windows release candidate)  
> **Working engine:** Unreal Engine 5.8 (stable), with a custom C++ simulation module

---

## 0. Executive decision record

| Decision | Choice | Rationale | Revisit when |
|---|---|---|---|
| Working title | **RANK//8** | Short, memorable rodeo vocabulary; slash/number give a modern competitive identity | Brand and trademark clearance |
| Product identity | Independent bull-riding **simulation**, not an officially licensed PBR game | Establishes clear rights boundaries | An authorized licensing agreement exists |
| Game engine | **Unreal Engine 5.8** | Available release, Linux editor support, Chaos, Control Rig, modern rendering | A proven production benefit justifies migration |
| Fox Engine | **Inspiration only** | Proprietary Konami technology; no publicly supported general developer license | Written authorization and SDK access are obtained |
| Simulation language | **C++20-compatible core**, according to UE toolchain support | Predictability, profiling, unit tests, modularity | Proven need to change |
| Scripting / iteration | Unreal Blueprints and data assets | Fast UI, effects, designer workflows, content configuration | Gameplay bottlenecks warrant native implementation |
| Starting experience | **Single-player Quick Ride + Physics Lab** | Focuses development on the core skill loop | Core loop passes acceptance tests |
| First playable scope | **One bull, one rider, one arena, one eight-second attempt** | Feasible and objectively testable | Vertical slice completed |
| Primary update target | 120 Hz core simulation; 60 fps presentation at 1080p as a **target**, not a promise | Responsive controls and adequate tuning resolution | Profiling invalidates the target |
| First release scope | Offline single-player | Avoids networking complexity in a physics-sensitive MVP | After simulation architecture is stable |
| Determinism | Deterministic command/event log at core boundary; measure any Chaos divergence | Reproducible debugging without claiming universal engine determinism | Cross-hardware validation has evidence |

**Naming caution:** `RANK//8` is a **working name**, not a legally cleared trademark. Before public branding or monetization, search USPTO, relevant national registries, storefronts, domains, and social accounts; obtain legal review as appropriate.

## 1. Product vision

### 1.1 High concept

`RANK//8` is a high-fidelity, skill-based bull-riding game. It combines readable physical feedback with the uncertainty of a powerful animal's movement. Players develop balance, timing, anticipation, and recovery rather than memorizing a quick-time-event sequence.

The bull is not a vehicle. It is a separately simulated body driven by a bounded behavioral policy and physical capabilities. The rider is not a pose glued to a saddle. Their pelvis, torso, arms, legs, and riding hand respond to accelerations, contact forces, anatomical range of motion, and player intent.

**A qualified ride lasts eight seconds; the sensation of earning those eight seconds is the product.**

### 1.2 Core fantasy

- Prepare in a narrow chute, rope in hand, feeling the anticipation of an unpredictable start.
- Launch into a violently dynamic ride in which every displacement of the bull has an observable physical consequence.
- Notice the onset of instability early enough to counter it through skill.
- Hear the horn at eight seconds—or analyze a buck-off to learn precisely what went wrong.
- Watch an accurate replay from broadcast, cinematic, and diagnostic views.

### 1.3 Design pillars

1. **Physical legibility.** Strong motion communicates causal forces before the player reads a UI gauge. Camera, animation, audio, and haptics reinforce the same event.
2. **Two athletes, one coupled system.** Bull action and rider response are interdependent but separately controllable and observable.
3. **Skill over memorization.** Bulls have tendencies and individual traits, yet exact sequences vary under consistent, seedable rules.
4. **Authentic presentation.** Arenas, tack, dust, commentary, crowd, and replays should look like professional televised rodeo without imitating protected brands.
5. **Respect and realism.** Avoid cruelty-as-entertainment features, graphic injury rewards, and unsupported claims that any behavior precisely models real animal motivations.
6. **Engineering transparency.** Every failed ride should be diagnosable through telemetry, reproducible seeds, and recorded inputs.

### 1.4 Audience and positioning

- Fans of technical sports sims and rodeo culture.
- Players who enjoy mastering difficult, physically grounded control systems.
- Spectators attracted to eight-second competition, highlight reels, and leaderboard challenges.
- Optional future training/educational demonstrators: **not** a substitute for real safety instruction.

### 1.5 What the game is not

- Not an unauthorized Fox Engine port or distribution.
- Not an officially licensed PBR product unless separately negotiated.
- Not a ragdoll comedy game where randomness replaces skill.
- Not a realistic animal training or welfare-science simulator without specialist validation.
- Not multiplayer, an open world, or a live-service game in the MVP.

## 2. Player experience and progression

### 2.1 Core ride loop

```text
SELECT BULL + ARENA + RIDER CONFIG
             |
             v
     PRE-RIDE / CHUTE SETUP
             |
             v
      CHUTE RELEASE EVENT
             |
             v
    EIGHT-SECOND SIMULATION  ------> BUCK-OFF / RULE VIOLATION
             |                              |
             v                              v
     QUALIFIED RIDE / HORN             NO QUALIFIED SCORE
             |                              |
             +--------------+---------------+
                            |
                            v
                     REPLAY + ANALYSIS
                            |
                            v
               ADJUST / PRACTICE / COMPETE
```

### 2.2 Game modes

| Mode | Purpose | Milestone |
|---|---|---|
| **Quick Ride** | Pick bull, difficulty, arena, start immediately | MVP |
| **Ride Lab** | Slow motion, force visualization, replay, seeded trials, control telemetry | MVP |
| **Practice Chute** | Train individual corrections with gentle or limited motion | Vertical slice |
| **Event Night** | Multiple rounds, leaderboard, announcer, rider cards, draws | Post-MVP |
| **Career** | Rider development, invitations, ranking, sponsorship fiction, progression | Post-MVP |
| **Bull Book** | Record traits, tendencies, performance history, observed patterns | Post-MVP |
| **Challenge Trials** | Fixed seed and standardized rider loadout for comparable runs | Post-MVP |
| **Online events** | Verified competitive multiplayer or asynchronous ghosts | Future research |

### 2.3 Skill progression

- **Beginner:** simplified support, wider grip stability margin, contextual control advice.
- **Intermediate:** independent hips and torso, free-arm timing, narrower assistance window.
- **Simulation:** realistic control lag, no hidden recovery boost, measured physical limitations.
- All assists are declared in the result metadata; assisted and unassisted scores are distinct in competitive modes.
- Difficulty must not silently change bull mass, gravity, or physical laws. Difficulty may select stronger bulls, tougher behavior policies, or explicit rider assists.

### 2.4 Failure should teach

After each buck-off, present **a short diagnosis** based on measured state, e.g.:

- `Loss of lateral balance at 4.18 s — torso correction was 0.22 s late.`
- `Riding-hand constraint exceeded available grip load during the second direction change.`
- `Free-arm contact detected at 6.47 s — ride invalidated.`

Do not assert psychological intentions such as “the bull tricked you” unless explicitly labeled as dramatic commentary. Offer a replay overlay that makes the physical cause visible.

## 3. Competition rules and scoring

### 3.1 Baseline rules

Use public bull-riding rules as a **reference**, with an independent `RANK8_STANDARD` ruleset. The reference format is an eight-second ride, one hand holding the bull rope, a free hand that must not touch the rider or bull, and a combined 100-point scoring scale: up to 50 for bull performance plus up to 50 for rider performance after a qualified ride. **Official application and judging are more nuanced; this game's scoring algorithm is an approximation, not a PBR-certified judging tool.**

- **Timer start:** triggered by a tested release/crossing event in the chute state machine; confirm exact event convention with rules specialists before using “official” language.
- **Qualification:** `elapsed >= 8.000 s` before any earlier disqualifying event, subject to timestamp ordering and the chosen ruleset.
- **Early failure:** loss of riding hand, buck-off/ground event, or disqualifying free-hand contact.
- **Free-hand checks:** self-contact, bull contact, and relevant gear/contact classes defined in a validated event filter. Avoid false positives from collision jitter.
- **Bull score:** measurable regardless of whether the rider completes eight seconds, but only an eligible qualified ride receives a **combined** ride score.
- **No score:** show recorded buck-off time and optionally independent bull performance telemetry; do not present a fabricated qualified ride score.
- **Review:** rules judge processes a timestamp-ordered event log; replay can reconsider outcomes in a future feature.

### 3.2 Proposed simulation scoring — explicitly not official

For a qualified ride, the following **design weights are placeholders** until tested against recorded competition footage and reviewed by people familiar with bull-riding judging:

```text
Rider score (0..50):
    40% balance and centered response
    25% controlled recovery under high acceleration
    20% movement timing and motion matching
    15% free-arm / posture quality

Bull score (0..50):
    25% kick amplitude and repeatability
    20% vertical lift / power
    20% body roll, spin, and direction changes
    20% acceleration / difficulty
    15% athletic variety and controlled movement

Qualified ride score = Rider score + Bull score
```

**Calibration rule:** do not simply map normalized features to a “perfect 50”; establish empirical ranges with judged reference footage, expert review, and inter-rater consistency testing. Clip features to documented safe domains; be transparent that video-based estimates can be uncertain.

### 3.3 Rules engine API

```text
RideResult EvaluateRide(
    Ruleset rules,
    TimestampedEvent[] events,
    RiderStateHistory rider,
    BullStateHistory bull,
    ScoringProfile calibration
)
```

`RideResult` must include `qualified`, `reason`, `official_time_s` (game's authoritative clock), `bull_points`, `rider_points` (nullable), `total_points` (nullable), `assistance_level`, `ruleset_version`, `simulation_version`, and `evidence_event_ids`.

## 4. Physics design: separate but coupled systems

### 4.1 Principle

**Physical simulation creates motion. Animation renders it.** Rigs may guide active poses, but cannot reposition either athlete in a manner that bypasses load transfer, constraints, or failure detection.

The simulation should be built incrementally. Trying to simulate every bone, muscle, hoof, rope fiber, and skin fold in version one will create an untestable system.

| Fidelity tier | Bull | Rider | Purpose |
|---|---|---|---|
| **F0 / harness** | Configurable 6-DOF root + scripted actuator envelope, ground collision | Simplified inverted-pendulum torso + seat and hand constraints | Prove input response and failure logic |
| **F1 / first playable** | Rigid torso/pelvis segments, 4 hoof contacts, bounded buck and turn generators | Articulated pelvis, thorax, arms and legs with force-limited joints | First convincing eight seconds |
| **F2 / production** | More nuanced front/rear body articulation, gait contact, neck and head, calibrated actuation | Full-body active ragdoll, realistic joint ranges and soft contact | Visual/physical believability |
| **F3 / optional research** | Parameter-estimated movement from annotated footage; dynamic muscle proxies | Inverse dynamics and robust sensitivity estimates | Authenticity improvements after evidence |

### 4.2 Units and coordinate conventions

- C++ core: **SI units** (`m`, `kg`, `s`, `N`, `N·m`, `rad`). Use type aliases or dedicated unit wrappers; do not silently mix Unreal centimeters with meters.
- Unreal boundary: explicit conversions (`1 m = 100 UE cm`) in dedicated adapters.
- World-up axis: Unreal `+Z`; document body-local forward/right/up basis in one header.
- Rotation order: quaternions for rigid-body orientation; no fragile Euler accumulation.
- Right-handed versus Unreal coordinate transformations must be tested at the adapter boundary, including torque sign.
- Measurements and initial parameter ranges are **tuning assumptions**, not verified biological constants.

### 4.3 Core dynamics

For each selected rigid segment or equivalent reduced body model:

\[
 m\dot{\mathbf v}=\sum_i\mathbf F_i + m\mathbf g
\]

\[
 \mathbf I\dot{\boldsymbol\omega} + \boldsymbol\omega\times(\mathbf I\boldsymbol\omega)=\sum_j\boldsymbol\tau_j
\]

The player can influence rider joint torques and weight distribution, not directly manipulate world-space COM position. For a body contact point, torque arises from the moment arm and contact force:

\[
 \boldsymbol\tau=\mathbf r\times\mathbf F
\]

**Important:** physically authentic movement also requires anatomically bounded joint ranges, sufficient actuator power, traction, contact geometry, and stable constraint solving. The above equations alone do not generate credible bull behavior.

### 4.4 Contact model

Contact groups are independently configurable and logged:

| Contact | Required state | Failure or transition |
|---|---|---|
| Front / rear hoof to dirt | Position, velocity, normal impulse, shear estimate, slip | Loss of traction and landing recovery |
| Rider seat / thighs to bull torso | Distributed support force, tangential relative motion | Sliding/seat separation |
| Riding hand to bull rope | Rope reference point, force/torque impulse, grip limit, tension | Loss of primary attachment |
| Lower legs / boots | Contact patches, squeeze limit, friction | Stabilization or lost support |
| Free hand to bull/rider/equipment | Contact classification and corroborated timestamps | Rule disqualification |
| Rider to ground | First valid collision and relative velocity | Buck-off result and post-ride ragdoll |

Use collision layers and a **contact-confirmation policy** (minimum impulse or dwell plus debouncing) for semantic rules. The threshold values belong to a versioned profile and require testing. Some game rules may treat any visually valid free-hand contact as disqualifying even when the measured force is tiny; classifier design needs expert validation.

### 4.5 Riding-hand and rope

The hand/rope coupling is a high-value subsystem. Start with a force-limited constrained anchor; later represent a simple rope path and stretch. Avoid a physically implausible infinitely stiff world-space weld.

- Grip depends on player setting, rider capacity, current rope tension, fatigue (if enabled), and hand position.
- Rope tension cannot become negative; slack transitions smoothly into tension.
- Breakaway is a **state transition** when capacity is exceeded for a validated interval or the hand is released; avoid single-step numerical spikes.
- Hand detach must not automatically equate to a ground impact event; preserve the exact failure reason.
- The bull's movement should not be altered merely to keep the rider aboard.

### 4.6 Rider actuation

Player inputs request target posture and bounded joint commands:

\[
 \boldsymbol\tau_{cmd}=\operatorname{clamp}\big(K_p(\mathbf q^*-\mathbf q)-K_d\dot{\mathbf q},\;-\boldsymbol\tau_{max},\;\boldsymbol\tau_{max}\big)
\]

This is a **design sketch**: angular errors require appropriate joint-space handling; clamp per joint; account for torque/power limits, damping, frame transforms, and constraints. Do not drop this pseudocode directly into production without such corrections.

The rider has separate limits for:

- Pelvis lean/rotation and motion rate.
- Spine bend, twist, damping.
- Shoulder range and free-arm inertia.
- Hip adduction, knee motion, ankle contact, boot pressure.
- Riding-hand strength and permitted wrist/shoulder configuration.
- Human reaction lag/assistance setting; make latency visible in diagnostics.

**Never apply a hidden force that drags the rider back to the bull as a default recovery mechanic.** If assistance is offered, implement and report it as a separate, explicit controller.

### 4.7 Bull dynamics and actuators

Start with a compact set of movement primitives that can be blended continuously within physical limits:

- **Bucking:** coordinated vertical impulse and torso/pelvis pitch trajectory.
- **Kick:** hindquarter extension/takeoff following usable ground contact.
- **Spin:** yaw motion under realistic ground-support and friction constraints.
- **Roll / twist:** bounded longitudinal and lateral oscillation.
- **Direction reversal:** change angular momentum over a nonzero interval.
- **Recovery:** foot placement and stable landings between explosive actions.

Bull joint actuators consume limits and must produce measurable contact loads. Do not add root motion that effectively teleports the animal through the physics step.

#### Suggested editable parameter categories

```yaml
bull_profile:
  identity: "TestBull_01"
  mass_kg: null                    # populate from an approved, evidenced profile
  body_inertia_kg_m2: null         # estimate from geometry or validated measurements
  center_of_mass_m: null
  hoof_friction_profile: "Dirt_Default_v1"
  max_joint_torque_nm: {}         # joint-specific; explicitly calibrated
  max_joint_speed_rad_s: {}
  buck_energy_envelope: null      # simulation budget, not literal animal physiology
  turn_preference: "right"
  recovery_skill: 0.5             # dimensionless gameplay trait
  intensity: 0.5                  # dimensionless gameplay trait
  variation_seed: 1218
  policy_version: "BullPolicy_v0"
```

**Avoid assigning fake real-world constants.** A blank parameter must be measured, estimated with source/provenance, or clearly labeled as a prototype value before validation.

### 4.8 Stability, integration, and threading

- Target fixed core step `dt = 1/120 s` (a proposed engineering budget, not an engine default).
- Collect commands at each physics tick; hold/interpolate render pose separately.
- Prefer an engine-supported asynchronous physics workflow rather than bespoke unsafe thread access.
- Enforce sane velocity, acceleration, actuator, penetration, and energy bounds.
- Time-stamp contacts in the same timebase as the rules engine.
- Profile solver iterations before raising substep rate.
- Disable nonessential collisions inside tightly constrained ragdoll body groups where appropriate.
- Use the Chaos Visual Debugger and Unreal Insights to inspect instabilities.
- If the coupled Chaos model proves insufficiently repeatable for testable scoring, isolate authoritative game-state evaluation in a separately testable reduced-order core and use Chaos as presentation/contact support; **do not silently maintain two contradictory physical worlds**.

### 4.9 Validation ladder

1. Ballistic rigid body matches analytic motion within documented tolerance.
2. Single body with zero torque conserves expected angular state within integration tolerance.
3. Contact impulse has correct sign and does not create unbounded energy at rest.
4. One-foot/one-hoof contact solves without sinking or exploding.
5. Static rider is stable on a stationary bull for repeated trials.
6. Single predictable buck transfers acceleration to rider.
7. Opposite-side correction measurably changes stability without violating torque limits.
8. Continuous pattern remains numerically stable for 30+ seconds, beyond the standard ride duration.
9. Identical seed and input stream produce matching event order within one validated build environment; quantify divergence across platforms.
10. Animated rig reproduces recorded positions within a measurable error budget without changing authoritative outcomes.

## 5. Input and feel

### 5.1 Controller map (proposed)

| Input | Default action | Mechanical effect |
|---|---|---|
| Left stick X/Y | Shift pelvis and lean request | Bounded rider mass/posture redistribution |
| Right stick X/Y | Torso twist/extension and free-arm guidance | Counter-rotation and inertial response |
| Left trigger | Leg squeeze | Increases allowed leg normal force up to limit |
| Right trigger | Riding-hand grip | Adjusts command for bounded hand grip capacity |
| Left bumper | Temporary stability focus (accessible assist only) | Declared assistance; no hidden invulnerability |
| Right bumper | Replay camera control after ride | Presentation only |
| A / South | Chute-ready confirmation | Pre-ride state transition |
| B / East | Abort before release / menu action | No scoring side effect |
| Start | Pause in permitted modes | No change to scored physics while running |

Keyboard bindings must be first-class and rebindable. Support controller dead zones, axes inversion, one-stick assist, and remapping. Do not require an analog trigger merely to make the game playable.

### 5.2 State feedback

- **No obligatory balance bar** in full simulation mode. Body language and spatial camera cues carry primary feedback.
- Optional tutorial overlay: rider COM projection, angular velocity, relative displacement, grip force/capacity, and likely dismount direction.
- Haptics correlate with events (hoof landings, rope jerk, large acceleration changes); avoid continuous indiscriminate rumble.
- Separate gameplay cues from actual sensor values. Example: a controller impulse is not a calibrated real-world acceleration measure.

### 5.3 Input pipeline

```text
Device event
  -> Enhanced Input action mapping
  -> input sampling / quantization
  -> timestamped RideInputCommand (sequence number + sim tick)
  -> limited rider actuator targets
  -> coupled simulation step
  -> authoritative RideState and rule events
  -> visual/haptic/audio presentation
```

Input must never directly set a skeletal mesh's world transform while a scored ride is active.

## 6. Bull behavior architecture

### 6.1 Behavior is not animation selection

A bull has persistent traits (turn preference, aggression/intensity proxy, recovery capability, stamina proxy, variation) and a bounded action-selection policy. **The policy selects physical intent; actuators produce motion through the simulator.** A choreographed seed may aid tutorials but must be explicitly labeled.

### 6.2 Policy state machine

```text
IN_CHUTE
   |
   v
RELEASE -> ACQUIRE_FOOTING -> BUCK_CYCLE -> DECIDE_ACTION
                                  ^                |
                                  |                +-> SPIN
                                  |                +-> KICK
                                  |                +-> REVERSE
                                  |                +-> RECOVER
                                  +-----------------+
                                         |
                                      WIND_DOWN
                                         |
                                    POST_RIDE_EXIT
```

Each state has entry conditions, minimum/maximum dwell times, actuator budgets, exit conditions, and safety fallback. No action can violate contact/torque limits merely because it was selected.

### 6.3 Fairness and individuality

- Difficulty arises from **physically supported** intensity, power, reaction patterns, and timing variation—not impossible speeds.
- Per-bull traits are exposed in the Bull Book after observation; no bull becomes an unbeatable random-number generator.
- Policies may condition on **coarse rider posture and current physical state**. Such adaptation must operate under reaction-time limitations and avoid supernatural omniscience.
- Same seed + same input + same profile should produce comparable challenge. Random numbers are drawn from an explicitly seeded generator and logged.
- Do not train self-modifying models in ranked matches in the MVP. For a later adaptive-bull feature, offline training with evaluation sets and locked/published model versions is safer and auditable.

### 6.4 AI baseline versus advanced research

| Stage | Approach | Reason |
|---|---|---|
| MVP | Hierarchical state machine + weighted transitions | Explainable, testable, tunable |
| Vertical slice | Short-horizon intent selection with action cooldowns | More distinctive bulls |
| Research | Offline learned policy from motion data | Requires data rights, validation and safety envelopes |
| Competitive deployment | Frozen policy snapshot, signed configuration and reproducible seed | Comparable leaderboards |

## 7. Characters, animation, and visual fidelity

### 7.1 Art direction

**Fox-like grounded presentation, not a clone:** plausible silhouettes, muscular weight, natural dust, rich low-key arena lighting, close facial details, purposeful camera shake, and clean cinematic transitions. Do not copy original Fox Engine assets, shaders, proprietary tools, or gameplay code.

Visual tone: **premium televised rodeo meets a demanding simulation lab**. Authentic without gratuitous injury effects.

### 7.2 Bull character pipeline

1. Gather licensed/reference footage from side, front, rear, and elevated angles.
2. Create anatomy-reviewed high-resolution sculpt in Blender.
3. Build production topology preserving shoulder, spine, abdomen, hip, and neck deformation.
4. Rig locomotion and bucking articulation with skinning-friendly pivots.
5. Build LODs and physics proxy bodies; proxies need not match render mesh triangles.
6. Export FBX or validated interchange format; check axis/scale once at boundary.
7. Create Physics Asset and establish root/hoof collision groups.
8. Implement procedural motion layers tied to actual physics state: foot planting, muscle motion, skin settling, tail and head secondary motion.
9. Validate pose silhouettes with slow-motion reference and expert feedback.
10. Build per-bull customization through materials, morphology constraints, and policy data.

### 7.3 Rider character pipeline

- Rig pelvis, thorax, neck, shoulders, elbows, wrists, hips, knees, and ankles around credible anatomical pivots.
- Use Full Body IK / Control Rig as a **render-facing** solve; ensure pose goals correspond to physically possible rider state.
- Active ragdoll joints may be controlled, but have bounded strengths and cannot secretly counteract all bull forces.
- Model rope-hand interaction, boot pressure, leg squeeze, head stabilization, and free-arm counterbalance.
- Tune visual smoothing to preserve high-frequency physical events; smoothing should not delay contact/disqualification signals.
- On buck-off, switch to post-ride ragdoll under safe collision handling; avoid graphic injury systems.

### 7.4 Arena and effects

- One indoor dirt arena with a functional chute, gates, rails, safe zones, judges’ vantage points, public-address audio, scoreboard, crowd tiers, and clear camera sightlines.
- Dirt deformation begins with decals/particles and contact-responsive textures; full persistent soil physics is not required for the first playable.
- Dust emission driven by hoof contact/slip, not a constant attachment to the animal.
- Dynamic lighting must keep the silhouette readable even in spotlights and particle-heavy scenes.
- Bullfighters/staff are visual and noninteractive in MVP; if later simulated, prioritize credible positioning and safety.

### 7.5 Camera system

- **Gameplay camera:** reactive tracking that does not wash out relative motion through excessive auto-centering.
- **Broadcast camera:** cinematic sideline and boom-style perspectives, avoiding disorienting cuts mid-correction.
- **Rider camera:** optional head/shoulder point of view with comfort settings.
- **Replay camera:** rewind, scrub, slow motion, free orbit, follow rider, follow bull, contact overlay.
- **Photo mode:** future non-authoritative camera; never modifies scored physics.

### 7.6 Audio direction

Hoof impacts, gate clank, rope and tack movement, breathing, announcer, localized crowd response, dirt sliding, and the eight-second horn. Impact energy and distance should modulate mixes; don't fire unrelated audio cues based on animation timestamps alone.

## 8. Accessibility, ethics, and safety of representation

- Rebindable controls, input inversion, one-stick assistance, tunable dead zones, tutorial difficulty, color-independent telemetry, subtitle support, audio mixing.
- Reduce-motion camera option, optional shake reduction, flash intensity limit, and motion-friendly replay defaults.
- No graphic animal injury, pain rewards, or mechanics that reward mistreatment.
- Consult bull-riding practitioners, animal-welfare specialists, and cultural stakeholders before claiming authenticity.
- Do not position gameplay as practical safety training or instructions for handling real bulls.
- Clearly disclose fictional bull names and fictitious events. Avoid PBR trademarks and competitor likenesses without licenses.

---
## 9. Software architecture

### 9.1 Layer diagram

```text
+-------------------------------------------------------------+
| Unreal Presentation Layer                                    |
| Renderer | Animation | Control Rig | Audio | UI | Cameras     |
+------------------------------+------------------------------+
                               ^
                       State / Events
                               |
+------------------------------+------------------------------+
| Gameplay Orchestration                                       |
| Ride GameMode | Chute FSM | Rules/Score | Sessions | Saves    |
+------------------------------+------------------------------+
                               ^
                               |
+------------------------------+------------------------------+
| RANK8 Simulation Facade                                      |
| Init() | Step() | Snapshot() | Events() | Reset() | Rewind()  |
+-------------+----------------+----------------+-------------+
              |                |                |
+-------------v---+   +--------v-------+   +----v----------------+
| Bull Behavior   |   | Rider Control  |   | Coupled Dynamics     |
| Action policy   |   | Input targets  |   | Contacts / forces    |
| Traits / seed   |   | Actuators      |   | Constraints / state  |
+-----------------+   +----------------+   +---------------------+
              \                |                /
               \               |               /
                +--------------v--------------+
                | Telemetry, replay, tests      |
                | Versioned input / state log  |
                +-----------------------------+
```

### 9.2 Module contracts

| Module | Responsibility | Explicitly does **not** own |
|---|---|---|
| `R8Core` | SI units, core types, clocks, math adapters, seedable RNG | Presentation and UObjects |
| `R8Dynamics` | Coupled bull/rider state integration, forces, contacts, joint command application | Camera or score presentation |
| `R8BullAI` | Action selection and bounded actuator targets | Arbitrary body teleportation |
| `R8Rider` | Translate sampled player input into bounded torque/posture/grip commands | Directly adjusting world transforms |
| `R8Rules` | Classification and evaluation of timed events; scoring | Altering simulation to make an event pass |
| `R8Telemetry` | State logging, event traces, trace schema and replay recordings | Changing authoritative state during playback |
| `R8Unreal` | Adapter from core state to UE actors and animation | Hidden game-rule decisions |
| `R8Game` | UI, modes, game session, save metadata, audio and cameras | Owning uncaptured solver state |

### 9.3 Suggested Unreal class names

The following are **proposed names**, not existing classes or guaranteed compile-ready API definitions:

```cpp
class AR8RideGameMode;          // lifecycle / results
class AR8BullActor;            // bull presentation + dynamics adapter
class AR8RiderCharacter;       // rider presentation + controller adapter
class AR8ArenaDirector;        // venue, gates, sound, broadcast
class UR8RideSessionComponent; // authoritative session data
class UR8InputSampler;         // Enhanced Input -> tick commands
class UR8ReplaySubsystem;      // record/playback orchestration
class UR8TelemetrySubsystem;   // diagnostics and exports
class UR8BullProfileData;      // DataAsset describing bull traits
class UR8RulesetData;          // versioned game rule parameters
```

Keep engine-facing and standalone code isolated. `R8Core` should compile under normal unit-test tooling without launching Unreal Editor. If a source file needs `UWorld` for a simple vector or clock, the abstraction boundary is probably wrong.

### 9.4 Physics ownership strategy

**Option A — preferred prototype:** use Chaos as the authoritative rigid-body and contact solver; a custom C++ control/telemetry layer applies physical intents. Test input/seed replay and measure reproducibility rather than assuming bitwise determinism.

**Option B — contingency:** a custom, deterministic reduced-order coupled simulator owns authoritative state; Chaos follows that state for selected contact/secondary effects. This requires extensive validation to avoid visible disagreement between game logic and collision geometry.

**Selection gate:** Run both approaches only if Option A fails to satisfy reproducibility or stability acceptance tests. Do not implement parallel full physics engines as speculative infrastructure.

### 9.5 Project directory structure

```text
RANK8/
├── README.md
├── LICENSE                         # Choose deliberately before publication
├── CONTRIBUTING.md
├── CODE_OF_CONDUCT.md
├── .gitignore
├── .gitattributes                  # Git LFS for approved large assets
├── Config/
│   ├── DefaultEngine.ini
│   ├── DefaultGame.ini
│   └── DefaultInput.ini
├── Content/
│   ├── Arena/
│   ├── Bulls/
│   ├── Riders/
│   ├── Materials/
│   ├── Audio/
│   ├── UI/
│   └── Maps/
├── Source/
│   └── RANK8/
│       ├── RANK8.Build.cs
│       ├── Core/
│       ├── Dynamics/
│       ├── BullAI/
│       ├── Rider/
│       ├── Rules/
│       ├── Replay/
│       ├── Presentation/
│       └── Modes/
├── Plugins/
│   └── R8Simulation/               # Consider after vertical slice
├── Data/
│   ├── bulls/
│   ├── riders/
│   ├── rulesets/
│   └── calibrations/
├── Tests/
│   ├── Unit/
│   ├── Integration/
│   ├── GoldenRuns/
│   └── Performance/
├── Tools/
│   ├── telemetry_viewer/
│   ├── profile_validation/
│   └── reference_annotation/
├── Docs/
│   ├── architecture/
│   ├── physics/
│   ├── art/
│   ├── rules/
│   ├── ADRs/
│   └── reference_licenses/
└── .github/
    ├── ISSUE_TEMPLATE/
    └── workflows/
```

**Asset policy:** do not commit third-party content, reference video, code, or models without documented usage rights. Use `.gitignore` for `Intermediate/`, `Saved/`, and generated binaries. Choose Git LFS before committing substantial binary Unreal assets.

## 10. Data contracts and telemetry

### 10.1 Simulation input

```cpp
// Conceptual core data contract; names/types are examples.
struct RideInputCommand {
    uint64_t simulation_tick;
    uint32_t command_sequence;
    float pelvis_lateral;       // normalized [-1,1]
    float pelvis_fore_aft;      // normalized [-1,1]
    float torso_twist;          // normalized [-1,1]
    float torso_extension;      // normalized [-1,1]
    float leg_squeeze;          // normalized [0,1]
    float grip_request;         // normalized [0,1]
    uint32_t assist_mask;
};

struct RideSessionKey {
    uint64_t bull_seed;
    uint64_t session_seed;
    uint32_t sim_schema_version;
    uint32_t ruleset_version;
};
```

Use a numeric tick instead of free-running wall-clock timestamps as the source of truth for simulation. Provide a mapping from rendered/audio time back to the authoritative tick for replay.

### 10.2 Simulation state snapshot

**Proposed serialized fields:**

```json
{
  "schema_version": 1,
  "ride_id": "local-dev-example",
  "tick": 240,
  "sim_time_s": 2.0,
  "engine_version": "5.8.x-pinned-in-build",
  "sim_build_hash": "example-only",
  "ruleset": "RANK8_STANDARD_v0",
  "bull": {
    "profile": "TestBull_01",
    "position_m": [0.0, 0.0, 0.0],
    "orientation_xyzw": [0.0, 0.0, 0.0, 1.0],
    "linear_velocity_mps": [0.0, 0.0, 0.0],
    "angular_velocity_radps": [0.0, 0.0, 0.0],
    "action": "BUCK_CYCLE"
  },
  "rider": {
    "pelvis_position_m": [0.0, 0.0, 0.0],
    "com_position_m": [0.0, 0.0, 0.0],
    "pelvis_lean_rad": 0.0,
    "torso_twist_rad": 0.0,
    "hand_attached": true,
    "grip_load_n": 0.0,
    "grip_capacity_n": 0.0,
    "balance_error_rad": 0.0
  },
  "contacts": [],
  "events": []
}
```

The zero values are structural examples, **not valid initial physical conditions or calibration recommendations**.

### 10.3 Event schema

Every event should carry:

| Field | Type | Notes |
|---|---|---|
| `event_id` | UUID/string | Unique within a ride |
| `tick` | uint64 | Authoritative chronological order |
| `sub_tick_order` | uint32 | Deterministic ordering if same tick |
| `event_type` | enum | e.g. `CHUTE_EXIT`, `HAND_RELEASE`, `FREE_HAND_CONTACT`, `RIDER_GROUND_CONTACT`, `HORN` |
| `actor_id` | string | Bull, rider, component, arena |
| `contact_pair` | optional tuple | Body/physics shape IDs |
| `impulse_n_s` | optional float | Contact impulse, not force |
| `confidence` | float | For classified events requiring filtering |
| `rule_effect` | optional enum | `NONE`, `DISQUALIFY`, `QUALIFY`, `REVIEW` |
| `source` | enum | `PHYSICS`, `RULES`, `GAMEPLAY`, `DIAGNOSTICS` |

**No inferred event** may silently replace a raw physical event. Keep both when a debouncer or classifier affects rules.

### 10.4 Replay modes

1. **State playback:** interpolates recorded authoritative transforms; exact visual reproduction at reasonable storage cost. Required for MVP.
2. **Input replay:** reruns commands and seeds through the simulation; validates numerical drift. Required in development tests.
3. **Hybrid replay:** use periodic state checkpoints and event-aligned interpolation for low bandwidth. Future.

Record build and config fingerprints. A replay generated on a newer physics version is not guaranteed to be physics-reproducible without a compatible solver; state playback should remain available.

### 10.5 Telemetry package

Minimum channels at each tick or sampled diagnostic frequency:

```text
ride_id, tick, sim_time, seed, sim_version
bull_root_position, bull_linear_velocity, bull_angular_velocity
bull_body_pitch, bull_body_roll, bull_body_yaw_rate
bull_action, bull_action_phase, bull_ground_contact_count
rider_com, rider_pelvis_orientation, rider_torso_orientation
rider_relative_position, rider_relative_velocity
rider_angular_velocity, rider_target_joint_torques
rider_actual_joint_torques, rider_grip_load, rider_grip_capacity
seat_normal_force, thigh_contact_force, boot_contact_state
rider_balance_error, rider_assist_state, input_command
free_hand_contact_flag, hand_attached, fall_event, score_event
solver_time_ms, contact_count, constraints_error, energy_drift
```

Export CSV for analysis and a binary replay file for high-frequency histories. Provide exact units and body-frame conventions in a generated schema document; don't depend on variable names alone.

## 11. Scoreboards, UI, and analytics

### 11.1 Gameplay HUD

- Eight-second clock with 0.01-second display precision, but **authoritative adjudication at simulation-tick resolution**.
- Bull/rider identification and round status.
- Simplified contextual guidance in beginner mode only.
- Immediate clear outcome: **QUALIFIED**, **BUCK-OFF**, **NO SCORE**, or **REVIEW**.
- Optional telemetry debug view is hidden from cinematic gameplay by default.

### 11.2 Results view

- Exact recorded ride time; reason for failure/qualification.
- Rider points, bull points and combined score only when valid for the selected ruleset.
- Bull performance card and prior history, clearly separated from official sanctioning.
- Three largest destabilizing events, with synchronized replay bookmarks.
- `Retry same seed` and `New variation` are distinct buttons; show seed ID in the laboratory.

### 11.3 Developer lab

At minimum:

- Timestamp chart for rider balance error and bull yaw/pitch/roll.
- Overlay COM projections and contact force vectors.
- Replay frame/tick scrubber, 0.1x–2x playback, camera switching.
- Adjustable parameter DataAssets with change history.
- Run comparison tool: baseline versus new controller policy, same seed and input stream.
- Captured performance metrics and warnings for solver instability.

## 12. Performance and hardware targets

### 12.1 Reference workstation

Development baseline: an Intel i9 desktop, NVIDIA RTX 2080 Super, approximately 35 GB RAM, and a 3 TB SSD, using CachyOS Linux/KDE. **These are project-planning assumptions based on the developer's reported setup, not a verified benchmark.**

### 12.2 Initial targets

| Metric | Initial target | How to measure |
|---|---|---|
| Gameplay frame rate | 60 fps target at 1920×1080 with scalable settings | Unreal Insights, GPU profiler, capture median + P95/P99 frame time |
| Core simulation | 120 Hz candidate | Measure all steps and missed-step rate |
| Core step time | Aim below 2 ms average on target CPU as a *budget*, not a guarantee | Per-stage timing under worst-case patterns |
| Input-to-motion latency | As low as practical; baseline and compare variants | Controller stimulus to measured motion in-frame |
| Replay memory | Bound 30-second diagnostic capture | Memory profiler and serialization test |
| Loading | Avoid visible stutter at chute release | Trace asset streaming and shader activity |
| Rendering | Offer medium/high presets; no ray tracing requirement | Frame captures during dust-heavy buck sequences |

If 120 Hz is too expensive or unstable, profile first; then choose 90/100/60 Hz based on measured stability and responsiveness. Do not reduce simulation frequency without updating recorded replay/schema expectations and retesting contact rules.

### 12.3 Graphics strategy

- Start with low-complexity meshes and simple materials before hero assets.
- Bake suitable detail into normal maps; prefer efficient LODs and instancing for audience assets.
- Use Lumen selectively; offer scalable shadow/reflection quality and dust density.
- Separate gameplay-critical silhouettes from atmospheric visual noise.
- Test Linux and Windows separately; a development result on CachyOS is not proof of Windows release performance.

### 12.4 Linux setup checklist

1. Confirm GPU driver and Vulkan operation (`nvidia-smi`, `vulkaninfo` when available).
2. Get **authorized Unreal 5.8 Linux editor** via Epic's Linux distribution instructions or permitted source workflow.
3. Verify engine compilation and a blank C++ project before copying project code.
4. Use the Unreal-selected Clang/toolchain; avoid mismatched system compiler assumptions.
5. Configure version control and Git LFS for large binary assets.
6. Open a blank test level; verify editor rendering, input devices, and physics debug tools.
7. Build a packaged Linux Development configuration from a clean checkout.
8. Record engine commit/version, NVIDIA driver, Vulkan runtime, C++ toolchain, and OS kernel in each performance report.

**CachyOS caveat:** Epic validates particular Linux environments. An Arch-based desktop may work but can surface runtime/library/toolchain incompatibilities. Use an isolated toolchain or validated environment for release builds if necessary, rather than modifying working system libraries recklessly.

## 13. Build pipeline, version control, and collaboration

### 13.1 Source control

- Git for source/config/text; Git LFS for `.uasset`, `.umap`, and selected large files.
- Protect `main`; require green tests for mergers and code reviews for changes affecting physics/rules.
- Prefix commits/PRs with subsystem (`physics:`, `bull-ai:`, `rules:`, `art:`, `tooling:`).
- Document engine upgrades in a dedicated architectural decision record (ADR).
- No machine-generated binary or nonlicensed footage in the repository.

### 13.2 Branch model

```text
main                 green, reproducible build
feature/r8-###       scoped changes with tests
research/<topic>     exploratory, never auto-merge to main
release/<version>    stabilized release branch
```

### 13.3 CI checks

**On every PR:** formatting/static checks, standalone core unit tests, config schema validation, deterministic seed-suite, and content/licensing lint where possible. Add UE compilation and automation tests once CI infrastructure is available. If Linux CI hardware is limited, separate fast headless core tests from slower engine tests and clearly surface unrun checks.

### 13.4 Release requirements

- Build instructions work from clean checkout.
- No missing asset references or nonlicensed required dependencies.
- No blocking physics instability or critical scoring bug in baseline tests.
- Performance is reported on at least one supported graphics configuration.
- Replay and rule outcomes remain consistent within declared support boundaries.
- Save/load version migration documented.

## 14. Detailed production roadmap

A milestone is **complete only when its acceptance criteria pass**. Sprints are sequencing aids, not guaranteed time estimates.

### Phase 0 — preproduction and environment

**Deliverables:** project skeleton, one-page scope contract, engine checkout, development build, source control.

- [ ] **R8-001** Verify name availability; record provisional branding and rights risks.
- [ ] **R8-002** Create Unreal 5.8 C++ project `RANK8`; start an empty arena test map.
- [ ] **R8-003** Establish Git repository, `.gitignore`, `.gitattributes`, Git LFS, README.
- [ ] **R8-004** Add `Docs/ADRs/0001-engine.md` and lock engine/toolchain version.
- [ ] **R8-005** Implement `R8Core` SI/UE unit adapters and tests for axes, scale, torque sign.
- [ ] **R8-006** Build packaged Linux smoke test from clean checkout.

**Gate G0:** blank playable UE executable launches, receives controller/keyboard input, and can display a simulated clock. No physics implementation required.

### Phase 1 — first mechanical eight seconds

**Deliverables:** simplified bull, rider body, one loop of action, losses and qualification.

- [ ] **R8-007** Add tick-stable authoritative ride clock, session ID, and event ordering.
- [ ] **R8-008** Implement simple bull rigid-body/root harness and a single bounded buck primitive.
- [ ] **R8-009** Add ground-plane and explicit dirt-contact profile; instrument root and ground force.
- [ ] **R8-010** Implement rider pelvis/torso reduced-order model with support point and one hand anchor.
- [ ] **R8-011** Add bounded rider lean corrective action from keyboard and gamepad.
- [ ] **R8-012** Implement loss-of-contact/hand-detach and eight-second result evaluation.
- [ ] **R8-013** Record full input/event streams; basic CSV export; state-based replay.
- [ ] **R8-014** Write five golden tests: qualify, immediate slip, hand release, late slip, same-seed replay.

**Gate G1:** a player can launch, influence balance, survive or fail, and obtain a repeatable explanation. **No hero assets** before this works.

### Phase 2 — coupled bull and rider

**Deliverables:** physically credible full cycle with a small set of movement types.

- [ ] **R8-015** Replace harness bull with articulated segmented body and physics proxies.
- [ ] **R8-016** Add and test four hoof contact states, ground reaction forces and slipping.
- [ ] **R8-017** Implement physically bounded buck, kick, spin, and recovery actuation.
- [ ] **R8-018** Add rider limb joints, seat/thigh/boot contact and torso response.
- [ ] **R8-019** Model rope-hand capacity, attachment and detachment with correct impulse handling.
- [ ] **R8-020** Add timed free-hand and ground contact classification with event debouncing.
- [ ] **R8-021** Add finite-state bull policy and two configurable bull profiles.
- [ ] **R8-022** Run conservation/stability/contact benchmark suite across 100 seeded trials.

**Gate G2:** alternate bull strategies produce recognizable, fair physical differences; rider inputs have measurable causal value; no persistent instability during stress runs.

### Phase 3 — the first real-looking ride

**Deliverables:** production-grade prototype presentation without changing result causality.

- [ ] **R8-023** Integrate one legally sourced bull model, skeleton, and deformation setup.
- [ ] **R8-024** Integrate one rider rig with physics-driven Control Rig targets.
- [ ] **R8-025** Build chute release, arena ground, safety rails, and minimum crowd stand-in.
- [ ] **R8-026** Implement reactive gameplay camera and two replay cameras.
- [ ] **R8-027** Add hoof dust and impact audio from real contact telemetry.
- [ ] **R8-028** Implement HUD, outcome slate, and playable settings/rebinding menu.
- [ ] **R8-029** Compare reference video silhouettes and timing to the simulation; track defects.
- [ ] **R8-030** Profile and optimize the target workstation configuration.

**Gate G3:** a newcomer understands the outcome without debug overlays and a physics engineer can reproduce it with overlays.

### Phase 4 — scoring, character, and practice

- [ ] **R8-031** Implement independent `RANK8_STANDARD_v1` ruleset and versioned settings.
- [ ] **R8-032** Add explicitly approximate bull/rider scoring and calibration provenance.
- [ ] **R8-033** Add bull profiles with authored style traits, no unfair random spikes.
- [ ] **R8-034** Implement Practice Chute lessons and selectable explicit assists.
- [ ] **R8-035** Build Ride Lab charts: force, balance, contact, bull action, replay markers.
- [ ] **R8-036** Recruit practitioner review and resolve high-priority realism findings.

**Gate G4:** scoring is auditable, tutorials teach genuine input/physics relationships, and no claimed authenticity exceeds evidence.

### Phase 5 — demo-ready vertical slice

- [ ] **R8-037** Create three differentiated bulls and one polished rider loadout.
- [ ] **R8-038** Add an arena presentation pass, event audio, and concise announcer cues.
- [ ] **R8-039** Add ride challenge flow, title/menu, post-ride replay, and restart.
- [ ] **R8-040** Add accessibility defaults, graphics presets, and crash telemetry with opt-in privacy.
- [ ] **R8-041** Finish platform builds, licensing review, QA matrix, and baseline tuning pack.
- [ ] **R8-042** Conduct playtests with both novices and rodeo-aware testers; remediate blockers.

**Gate G5:** a compelling stand-alone demo playable repeatedly, reliably, and without development tools.

### Phase 6 — expansion (outside initial commitment)

- Career mode and fictional world tour.
- Original professional-looking event brands and venues.
- Bull breeding/lineage **as fictional stats only** (avoid implied real welfare guidance).
- Seasonal challenge boards, ghost comparisons, and deeper stats.
- Asynchronous events with signed run artifacts; online only after anti-cheat and replay architecture are proven.
- Offline-trained adaptive bull policy with audited bounds and frozen competitive versions.
- Photo mode, controller haptics, richer crowd, commentary, and cinematic broadcast tooling.

## 15. Prioritized product backlog

| Priority | Epic | First issue | Why first |
|---|---|---|---|
| **P0** | Build/repository | R8-002 | No source-controlled project, no progress |
| **P0** | Unit/clock correctness | R8-005, R8-007 | Prevents conversion and adjudication errors |
| **P0** | Core physics loop | R8-008–R8-012 | Defines the game before content production |
| **P0** | Replay and tests | R8-013, R8-014 | Makes tuning reproducible |
| **P1** | Coupled dynamics | R8-015–R8-022 | Distinguishing simulation feature |
| **P1** | Player-facing presentation | R8-023–R8-030 | Makes the simulation understandable and compelling |
| **P1** | Rules/score calibration | R8-031, R8-032 | Supports fair progression |
| **P2** | Practice and polish | R8-034–R8-042 | Turns a sandbox into a release |
| **P3** | Career/networked play | Phase 6 | Do not distract from core loop |

## 16. Acceptance test catalog

**All numeric thresholds below are initial engineering gates; revise after measured baselines and calibration.**

### 16.1 Functional and rules tests

| Test ID | Given | When | Expected |
|---|---|---|---|
| `R8-T001` | New ride, no disqualifying events | Clock reaches 8.000 s | `qualified=true`, horn event, result persisted |
| `R8-T002` | Valid ride | Riding-hand attachment fails at 7.999 s | `qualified=false`, hand-release event is causal |
| `R8-T003` | Valid ride | Hand releases at 8.001 s | Ride remains qualified, post-horn event retained |
| `R8-T004` | Valid ride | Verified free-hand contact at 4.2 s | No rider/combined score; DQ reason recorded |
| `R8-T005` | Contact jitter only | Invalid collision noise within debounce tolerance | No false disqualification |
| `R8-T006` | Multiple event types same tick | Evaluation runs | Explicit, documented ordering rule used |
| `R8-T007` | Same seed/commands/config/build | Run twice | Matching event sequence; quantified state tolerance |
| `R8-T008` | Modified controller | Run golden test set | No unreviewed event/score regression |
| `R8-T009` | Any assisted ride | Results generated | Assist type/version attached; competitive segregation works |
| `R8-T010` | Recorded state replay | Scrub and jump frames | No score mutation and stable event bookmarks |

For boundary tests `7.999`/`8.001`: store theoretical event time separately and ensure sub-tick handling or quantization policy is documented because 120 Hz ticks are approximately 8.33 ms apart. Do not claim that a 120 Hz discrete engine can adjudicate arbitrary millisecond differences without sub-tick timing support.

### 16.2 Physical sanity tests

- Zero force/torque produces the expected drift under gravity, not spontaneous rotation or energy gain.
- Constraint forces are finite and remain bounded under peak authored bull inputs.
- A stationary bull/rider configuration settles within measured pose and impulse tolerances.
- More grip capacity, all else equal, must not **decrease** attachment stability because of an implementation sign error.
- Reversing lateral counterbalance input produces an appropriately reversed target torque.
- A hoof can only generate contact reaction while it has a valid contact; unsupported midair turn/push must be diagnosed.
- Lost grip causes detachment, not solver explosion.
- A falling rider's visible pose matches the authoritative body within an error envelope.
- Scoring cannot diverge when graphics quality changes alone.
- Simulating many repeated seeded rides does not produce NaNs, runaway penetrations, or unbounded internal energy.

### 16.3 Usability tests

- At least 80% of test participants can start a ride and find its result after a short onboarding attempt (**proposed goal**).
- Most participants can explain the difference between shifting their hips and controlling their torso after training.
- A losing player can identify at least one causal event from the replay diagnosis.
- The tutorial does not teach inputs that bypass core limits.
- Keyboard-only mode and at least one controller mapping remain fully playable.

### 16.4 Performance tests

- Record GPU/CPU frametimes during chute release, peak dust, fast spin, buck-off, and replay.
- Compare P50/P95/P99 frame times across release builds, not only average FPS.
- No visible freezes at horn, result slate, or level restart.
- Replay export and import with 1000 recorded events preserves event IDs and ordering.
- A 30-second stress run completes without solver instability or physics time debt.

## 17. Risks, assumptions, and mitigations

| Risk | Likelihood/impact | Mitigation | Trigger for redesign |
|---|---|---|---|
| Trying to reproduce Fox Engine | High / blocking | Use authorized UE tools; aim for presentation feel, not proprietary implementation | Only reconsider with legal SDK access |
| Full-body physics too unstable | High / high | Reduced-order harness first; incremental constraints; profiling and replay | F2 model repeatedly fails stress tests |
| Bull animation feels artificial | High / high | Movement primitives grounded in contact; motion reference and reviews | Feedback cannot identify cause from footage |
| Rider controls feel arbitrary | High / high | Telemetry-linked tutorials, causal sweeps, designer/player study | Different input directions yield same effect |
| Unreal Chaos divergence | Medium / high | Input logs + state replay; measurable tolerance; clean same-build suites | Replay invalidates judging/diagnostics |
| Unreal version churn | Medium / medium | Pin 5.8 build; record upgrades and verify all golden runs | Required plugin/toolchain becomes incompatible |
| CachyOS graphics/toolchain mismatch | Medium / medium | Test engine base early; isolated build environment; NVIDIA/Vulkan checks | Can no longer package reproducibly |
| Asset/IP contamination | Medium / high | License provenance ledger; use original or appropriately licensed assets | Unverifiable source enters commercial build |
| Unauthentic scoring | High / medium | Label as approximate, seek qualified review and reference footage | Product claims “official” accuracy |
| High asset cost | Medium / high | Greybox to G2; one hero bull and rider only at G3 | Art consumes budget before fun is proven |
| AI unfairness | Medium / high | Locked policy, seeded reproducibility, physically bounded actions | Testers detect impossible or unrecoverable spikes |
| Public misunderstanding of animal treatment | Medium / medium | Respectful representation, advisor review, responsible marketing | Feedback identifies harmful framing |
| Online anti-cheat complexity | High / high | No multiplayer for MVP; signed reproducible results later | Scored event integrity cannot be verified |

## 18. Definition of done and engineering conventions

### 18.1 Feature complete

A feature is done when all of the following are true:

- Code is built and runs in the pinned engine environment.
- It has documented inputs, outputs, units, state ownership, and failure cases.
- It includes relevant unit/integration tests or a recorded reason testing is impractical.
- It produces useful telemetry for debugging if it affects ride outcomes.
- It does not introduce unexplained numerical instability, contact anomalies, or scoring regressions.
- Assets and external material have documented rights.
- Relevant performance data exists for the target workstation.
- User-facing controls and accessibility interactions are considered.
- A short demo video or reproducible seed demonstrates the result.

### 18.2 Code style principles

- Prefer small subsystems with explicit boundaries over global actor state.
- Pass time as an explicit simulation tick or `dt`, not an implicitly sampled frame delta in score logic.
- Use descriptive physical units in fields/functions (`torque_nm`, `mass_kg`, `angular_velocity_radps`).
- Do not couple rule adjudication to frame rate or graphics rendering.
- Never put physics corrections into animation Blueprints without a separately reviewed explicit mechanism.
- Version all serialization, data assets, calibration models, and behavior policies.
- Keep hardcoded experimental constants in labeled calibration profiles, not scattered literals.
- Every generated result must be reproducible through a seed, input stream, build hash, and config fingerprint to the supported degree.

### 18.3 Documentation policy

An architectural change requires: (a) decision and alternative considered, (b) why chosen, (c) measurable evidence, (d) migration effect, (e) rollback procedure.

## 19. First developer session: exact implementation order

The first session should **not** start by modeling a perfect bull. It should produce a project that boots and a single verifiable simulation timeline.

1. Create a new Unreal **Games → Blank → C++** project named `RANK8`, with the selected pinned 5.8 engine build.
2. Open it successfully in the Linux editor; save a plain `L_RideLab` map containing a flat ground mesh and one camera.
3. Initialize Git and ignore generated directories.
4. Add `R8Core` structs `RideInputCommand`, `RideEvent`, `RideState` and `RideSessionKey`.
5. Add an `R8RideClock` with a fixed integer `tick`, configurable `dt`, and an eight-second threshold expressed in integer ticks when exact divisibility allows.
6. Add a small object or placeholder bull primitive with a visible transform that follows a test actuator trajectory.
7. Add a placeholder rider object that receives a bounded lean command; render it as a capsule or cuboid.
8. Record each tick to a CSV/JSONL development log; include input and time.
9. Trigger qualification at eight seconds and a failure event on simulated detach. Confirm order with automated tests.
10. Replay one known input log and display the same events; commit the resulting vertical micro-slice.

### First-session exit artifact

```text
RANK8 launches
  -> opens L_RideLab
  -> user presses READY
  -> simulated bull begins a seeded oscillation
  -> player can lean a placeholder rider
  -> ride qualifies or fails based on model state
  -> results screen displays time/reason
  -> replay + event log available
```

**This is the first real game milestone.** Everything afterward improves the quality and fidelity of the same loop.

## 20. Sample backlog issue template

```md
# [R8-###] Concise imperative title

## Goal
One testable behavior, not a broad aspiration.

## Context
What system owns this behavior and why it matters.

## Dependencies
- R8-###

## Implementation
- [ ] Define state/units/contacts
- [ ] Add behavior and telemetry
- [ ] Integrate into UE presentation (if needed)
- [ ] Add regression test

## Acceptance criteria
- [ ] Given ... when ... then ...
- [ ] Same seed and inputs produce a boundedly equivalent result
- [ ] No unexpected scoring change
- [ ] Performance budget captured

## Evidence
Test logs, replay seed, screenshot/video, profiler capture.

## Out of scope
Explicit exclusions.
```

## 21. Example initial user stories

### US-01 — Feel the bull move

> As a player, I want the rider to visibly and physically react to a single buck, so I understand why balance is difficult.

**Acceptance:** with neutral input, a given buck creates a measured nonzero relative rider angular acceleration; controlled counterlean changes the measured outcome with correct sign and bounded strength.

### US-02 — Learn from losing

> As a player, I want to see exactly when and why I was bucked off, so I can improve on the next attempt.

**Acceptance:** failure result includes event timestamp, event reason, synchronized replay marker, and two relevant telemetry channels.

### US-03 — Compete under fair rules

> As a player, I want the eight-second standard and scoring to be consistent, so I trust the game.

**Acceptance:** qualification is evaluated from authoritative timed events, not animation state, graphics frame rate, or UI display precision.

### US-04 — Experience different bulls

> As a player, I want different bulls to feel distinct, so mastering one does not mean memorizing every ride.

**Acceptance:** two profiles show measurable and visually perceptible differences in turn preference, kick characteristics, and recovery without violating shared physical limits.

### US-05 — Debug like an engineer

> As a developer, I want seeded replays and force traces, so I can reproduce and fix instability or scoring errors.

**Acceptance:** logged commands and configuration can reproduce rules events in the validated build, and recorded authoritative-state playback is always available.

## 22. Open questions / research backlog

These questions should be answered with prototypes, practitioner interviews, measurements, or explicit product choices rather than invented certainty.

1. What is the desired skill ceiling: simulation purist, gamepad competitive, or both via separate rule brackets?
2. Is analog hand grip a satisfying mechanic or an exhausting extra control? Prototype A/B test.
3. What is the minimum articulated bull model that creates persuasive buck/spin dynamics and acceptable solver stability?
4. Which body contacts are necessary for perceived rider control versus cost-prohibitive complexity?
5. What reference footage is licensed for frame annotation and how will camera perspective distort measurements?
6. Can qualified practitioners help classify “good rider timing” objectively enough to calibrate scoring?
7. Are there reliable motion capture or force-plate datasets? Confirm rights and applicability before using.
8. What is the best compromise between physics stability and visually faithful free-arm motion?
9. How can a crowd experience remain believable at 60 fps on an RTX 2080 Super without excessive CPU draw calls?
10. What event and collision rules will be used for near-simultaneous hand release and horn?
11. Would a future `Fox-like cinematic preset` make the camera more compelling without obscuring forces?
12. Can seed-locked competitive challenge runs work across OS/hardware with declared numerical tolerances?

## 23. AI engineering collaborator brief

This may be copied into a coding-agent task or repository contributor guide.

> You are a senior Unreal Engine/C++ simulation engineer working on **RANK//8**, an independent physically grounded bull-riding simulator. Work only within the attached specification and the actual repository state. **Never claim a feature, test, or asset exists unless you have inspected it.** Favor verifiable physics over scripted pose tricks. First check the engine/toolchain build and tests; then implement the smallest dependency-ordered change. Preserve units, fixed authoritative timebase, explicit ownership boundaries, config versions, event provenance and meaningful telemetry. Avoid unauthorized Fox Engine assets/code, official PBR marks, and unlicensed media. Write tests for physical signs, contact transitions, eight-second rules, and input/replay behavior. If a feature requires assumptions, label them, put them in a data profile, and propose validation. Do not alter scoring to conceal solver problems. Finish each task by showing changed files, commands run, test outcomes, measurable caveats, and the next exact issue.

## 24. References and rights notes

**Engine documentation and availability**

- Unreal Engine 5.8 release: https://www.unrealengine.com/news/unreal-engine-5-8-is-now-available
- Unreal Linux development quickstart (version-check for engine build): https://dev.epicgames.com/documentation/en-us/unreal-engine/linux-development-quickstart-for-unreal-engine
- Unreal Engine physics/Chaos documentation: https://dev.epicgames.com/documentation/en-us/unreal-engine/physics-in-unreal-engine
- Unreal Engine Physics Asset Editor: https://dev.epicgames.com/documentation/en-us/unreal-engine/physics-asset-editor-in-unreal-engine
- Unreal Engine Control Rig overview: https://dev.epicgames.com/documentation/en-us/unreal-engine/rigging-with-control-rig-in-unreal-engine
- Networked physics overview (future, not MVP): https://dev.epicgames.com/documentation/en-us/unreal-engine/networked-physics-overview

**Rules reference**

- PBR 101 (public rules and scoring overview): https://www.pbr.com/about/pbr-101/
- PBR bull-riding basics: https://www.pbr.com/media/kd5jf4ct/2024_mediaguide_bull_riding_basics_32224.pdf

**Fox Engine rights / access background**

- Game Developer coverage of external Fox Engine licensing plans: https://www.gamedeveloper.com/programming/kojima-no-plans-at-present-to-license-fox-engine

**Interpretation limits:** These resources inform implementation choices and general competition understanding. They do **not** grant use of proprietary engines, trademarks, proprietary competitor data, videos, photographs, music, or likenesses. This project is independent and has no stated affiliation with PBR, Konami, or Epic Games. The scoring formulas, behavior model, goals, performance budgets, and architecture in this document are proposed designs and must be validated.

---

## 25. One-page north-star summary

**Name:** RANK//8  
**Pitch:** Survive eight seconds on a physically convincing bull using skill, balance, and anticipation, then watch an exact replay of why you succeeded or failed.  
**Hook:** The bull has physical agency; the rider is a constrained, player-controlled athlete; the rules and replay are authoritative.  
**Technology:** Unreal Engine 5.8, custom C++ simulation/behavior/control layer, Chaos for tested physics/contact, Control Rig/IK for presentation, Blender for assets.  
**MVP:** one bull, one rider, one arena, seeded Quick Ride, eight-second rule evaluation, grip/contact failure, replay, telemetry.  
**First action:** create the clean project and implement tick-based ride clock and event log before hero art.  
**Success:** the game feels challenging for physical reasons that can be measured, explained, practiced, and reproduced.

> **The bull creates the challenge. Physics determines the consequences. The rider earns the eight seconds.**
