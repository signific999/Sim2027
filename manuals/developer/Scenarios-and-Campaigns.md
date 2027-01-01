# Scenarios and campaigns

Working plan for refinement. Only the last-session checkpoint is part of the initial implementation. The proposals below describe future work.

## What the player keeps

A scenario places content in the world and suggests a player start. A mission adds optional goals and evaluation to that scenario. A campaign links missions and decides which consequences carry forward. Keep four independent records.

| Record | Lifetime | Example |
| --- | --- | --- |
| Authored scenario | Until edited | Starting fuel and approach geometry |
| Session checkpoint | Until replaced | A hook engaged with a moving wire |
| Campaign save | Per campaign playthrough | Aircraft left aboard, cargo delivered, supplies depleted |
| Player progress | Across playthroughs | Qualifications, best results, attempts |

Preserve ordinary free flight, standalone scenarios and existing XML. Restart uses the original setup. Resume continues the captured attempt. Replaying a recording must never award progress.

## Author campaigns without recompiling

Treat this as an acceptance criterion for every phase. Once the installed simulator supports all required behaviors, an author should be able to install, customize and run a new campaign using only content files. Follow the [vehicle and world definition roadmap](Vehicle-and-World-Definitions.md). The file organization and tooling below are proposals.

| External definition | What an author can change |
| --- | --- |
| Package manifest | Stable namespaced ID, version, dependencies, required capabilities, campaign entry points and local assets |
| Scenario | World content, participants, placements, suggested start, equipment, weather and clock |
| Mission | Scenario reference, role bindings, briefing, stages, objectives, triggers, allowed actions, grading and debrief |
| Campaign | Mission references, parameter values, prerequisites, outcome branches, retries, unlocks and carryover rules |

Keep existing standalone scenario XML usable without a package. Let several missions reference one scenario and several campaigns reference one mission. Expose named, typed parameters where authors need variation. Declare units, defaults, acceptable ranges and required capabilities. A mission can bind a role to the current player or a specific instance. A campaign can supply values only for parameters the mission exposes. Show the resolved values and their sources before launch.

### How capabilities grow

Start with a real exercise. Implement each new measurement, event or simulator action in native code with explicit inputs, a test and a working XML example. Keep specialized behavior where it belongs. Add shared abstractions when a second concrete use demonstrates the need.

For example, a recovery mission can bind an aircraft and a carrier, require a wire engagement followed by a sustained stop relative to that same deck, and return a bolter to the approach stage. An author can reuse it for a daylight lesson, a night qualification and a rough-sea retry by changing exposed weather, time, tolerances, assistance and attempt limits. The campaign might require two consecutive qualifying results and direct a failed attempt to practice. The simulator must first expose wire engagement, relative speed, timed conditions, retries and consecutive-result counting. A new arresting mechanism still requires engineering.

Use a bounded vocabulary of conditions and actions. Allow ordered stages, all/any groups, timers, counters and explicit outcome transitions. Define simultaneous event ordering, cancellation, retry resets and simulation-time semantics. Reject unbounded instantaneous cycles. Persist active stages, counters, deadlines, random state and consumed events. Keep executable scripts, arbitrary expressions and general interpreters out of content.

### Authoring reference for people and AI assistants

Write the reference alongside each capability and publish a consolidated guide with the campaign tools. Clearly separate supported syntax from planned features. Include the following.

1. Package layout, discovery, installation, dependency resolution, schema versions, compatibility, reload rules and save behavior after edits.
2. A field reference with spelling, types, units, defaults, limits, legal combinations, precedence and runtime effects. Document coordinate frames, clocks, role binding and the independent player start.
3. A machine-readable catalog of supported measurements, events, actions and parameters from the installed build. Include capability requirements and a way to list available content IDs.
4. Complete tested examples from a minimal standalone scenario through a reusable mission and a branching campaign. Include invalid examples and expected diagnostics.
5. A prompt-to-campaign walkthrough. Inspect installed capabilities, identify gaps, write the smallest package, validate references and progression, preview starts, exercise success and failure branches, then verify save and resume. Report unsupported requests explicitly and avoid silently substituting easier objectives.

Use the same loader and validation rules in the simulator, World Editor and command-line tools. Report errors by file, element, ID and field. Check missing dependencies, incompatible roles, invalid units, unknown required features, unreachable missions and missing outcomes. Provide a resolved preview and a way to test transitions without crediting player progress. Structural validation alone cannot establish that a mission is flyable.

**Release test.** With the same installed executable, create a second campaign using existing missions and changed parameters, add a remedial branch and install it without editing source. Verify both paths, resume mid-objective and confirm independent campaign progress. Remove a required capability from the test catalog and verify that validation names the missing requirement before launch.

## 1. Extend scenario authoring

### Choose how to enter a scenario

Make this the first enhancement. Selecting a scenario loads its content and offers two Startup Screen choices.

| Start option | Player placement |
| --- | --- |
| Use scenario start (default) | Follow the authored pilot placement, including an assigned vehicle or an on-foot start. Existing scenarios open as they do today. |
| Choose my start | Enable the usual location and vehicle controls. Initially suggest the scenario entry. Choose any compatible entry and either a new vehicle with its normal profile and livery or No vehicle for free camera. |

For example, load the Truman recovery scenario off Oahu. Fly out from a nearby runway in a separately selected aircraft, or start there with the free camera. In both cases the carrier and the original F-14B remain offshore and the automatic recovery proceeds. Switching back to the scenario start puts the pilot in the original aircraft.

- Keep the authored entry as the geographic reference for relative placements, scenery, local weather and water. Changing the player entry must leave those coordinates and the simulation instant unchanged.
- Override only the local pilot assignment. Preserve every authored vehicle, its identity, startup state, relationships and existing automation. Never spawn a second pilot or invent an autopilot for a vacated aircraft. Give a newly selected vehicle its own instance ID even when its type matches an existing one.
- Keep the scene running in free-camera mode. Support normal camera movement and viewing of scenario activity. Keep authored on-foot starts available through Use scenario start.
- Initially offer compatible entries on the scenario's planetary body. Explain unavailable choices and occupied spawn points. Extend cross-body starts once inactive locations have defined behavior.
- Make the same choices available through World Editor test launches and explicit command-line overrides. Keep launch choices separate from the authored XML. Restart repeats the chosen setup. Resume restores the actual checkpoint, including the chosen setup for later restarts.
- For future missions, distinguish goals bound to the player from goals bound to a specific instance. Offer unscored exploration when the chosen start cannot satisfy a required role.

Verify all three paths with the same scenario. Compare initial world positions, host links, regional weather and clock across starts. Check that a free camera leaves simulation time advancing, a same-type selection adds exactly one vehicle, and restart and resume retain the correct choice. Cover desktop and VR, launcher and command line, and legacy XML.

### Vehicle and environment definitions

Extend fuel, initial conditions and environmental controls. Share one validated XML representation between the simulator, World Editor and coding agents. Publish examples and a command-line validator with diagnostics by file, instance and field. Preserve unknown fields on edits.

- Resolve vehicle defaults, startup profile, loadout and scenario overrides in that order. Keep operating state independent of payload. Define tank mass in kg or fill percentage, reject ambiguous quantities, check capacity and balance. Later validate stores, ordnance and cargo against attachment capabilities.
- Give each instance a stable ID. Support geographic placement and relative position, orientation and velocity in a named host frame. Distinguish initial offsets from sustained attachment. Reject cycles and unavailable anchors.
- Save date, UTC epoch, local display zone, atmosphere, winds, ocean swell and time progression. Offer authored conditions, inherited settings and seeded ranges. Make editor preview versus saved weather explicit.
- Group placements by planetary body, with one clock. Begin with dormant snapshots for inactive locations. Specify motion and time evolution before enabling distant propagation.

Acceptance examples include a repeatable approach to a moving deck and a surface vehicle waiting on another body. Test existing scenarios, renamed instances, invalid loadouts and editor round trips.

### Scenario-controlled terrain and settlements

Let a scenario explicitly reference a versioned site package. Installing the package alone changes nothing. A campaign can reference the same site across missions or select successive authored construction stages. Keep fictional development separate from the shared geography catalog and source survey data. Use stable site and feature IDs for local navigation, editor selection and mission targets.

**First example.** Build a fictional dry-land Titan outpost with a graded strip, lit thresholds, apron, hangar and arrivals building. Start outside the site, approach from the air, land, taxi, disembark, pass through an airlock and descend to an underground residence. Resume inside the residence. Launch ordinary exploration at the same coordinates and verify that the original terrain returns.

#### Terrain and surface rules

- Author a body ID, planet-fixed longitude and latitude, a surveyed or illustrative source label, and a local east/north/up frame in metres. Specify heading clockwise from north and tie the local origin to the simulator's body-specific elevation datum. Resolve the design elevation once. Account for curvature when converting a local engineering plane to planetary heights.
- Author a runway centerline, grade, cross slope, width, shoulders and transition to natural ground. Preview cut and fill depths and approach obstructions. Cook the resulting heights, materials and exclusion masks offline for each required level of detail. No-data and zero coverage retain the underlying surface. Reject conflicting grades unless the author specifies precedence.
- Compose the engineered surface over resolved regional relief before liquid classification. Preserve Titan's distinction between bed and liquid level. Reject a wet runway footprint in the initial implementation. Apply paving, markings and rock exclusions to matching footprints. Derive contact normals from the same final triangles used for rendering. Include shadows, landing surveys and distant terrain in verification.
- Generate fixtures from runway geometry. Separate visible emissive markers from nearby illumination. Check both approach directions through Titan haze. Keep general airport navigation and landing guidance explicit opt-ins.

#### Interiors and access

Start with stairs inside an enclosed arrivals building. Use authored floors, ramps, walls, ceilings and portals for the lower level. Select support by elevation and connected space so a walker below the runway and an aircraft above can coexist. Keep exterior terrain intact over buried corridors. Test occlusion, light leaks, door states, blocked passages and player position across save and resume.

Add exposed hillside entrances later using a local terrain opening, fitted lining and matching collision boundaries. Do not open a hole until the replacement geometry and collision are ready. Reserve arbitrary excavation or deformable volumes for a demonstrated need.

#### Lifecycle and verification

Resolve the active package set before terrain queries and spawning. Share it with the editor, navigation, physics and renderer. Keep installed assets immutable. Scope derived pages and asynchronous results to the active package versions and construction stage. Stream detail within existing budgets. Keep collision available around occupants. Missing decorative content may warn and fall back. Missing required ground or interior assets must block an unsafe start or resume with an actionable diagnostic.

Test the same coordinates with the site off, on and off again, including distant starts, page transitions, boundaries, longitude wrapping, conflicting or malformed patches and a missing dependency. Compare editor, desktop and VR views against contact heights. Check that restart and resume restore the correct site revision and that changing the player entry never moves the settlement.

## 2. Evaluate standalone missions

Use optional, declarative objectives backed by native measurements and events. Resolve references and units before simulation. Start with entry, continuous dwell, configuration, relative stop and arrested landing. Add sequences, simultaneous requirements, alternatives, continuous constraints and optional grading as exercises need them. Use simulation time. Save timers, event consumption, objective state and metrics in checkpoints.

| Exercise | Required behavior | Edge cases |
| --- | --- | --- |
| Precision hover | Lift off, hold position, height and heading for 30 seconds, land within pad | Heading wrap, brief excursion, paused clock, resume mid-hold |
| Carrier recovery | Fly a manual final, engage a wire, stop relative to the designated deck | Bolter allows another attempt, wrong deck, wave-off, resumed arrest |

Use the existing automatic Truman recovery as a regression fixture. Keep manual qualification separate. Define thresholds with flight testing before adopting them for grading.

## 3. Teach and review

Add briefings, instructional prompts, practice and qualification modes. Separate completion from proficiency. Explain measured deviations in the debrief and link each to recording markers. Consider branching from a recording once continuation fidelity is proven.

### Spoken guidance from prerecorded phrases

Develop alongside the first manually flown approach lesson. Mission rules select coaching from measured conditions. The scenario supplies runway or moving-deck references and may assign a speaker. Campaigns can vary assistance by lesson. Keep assistance independent of grading and distinguish instructor advice from aircraft alerts.

- Author reusable voice packs with stable phrase IDs, transcripts, language, speaker, WAV assets and optional alternate takes. Generate speech offline or record it. Prefer 48 kHz mono 16-bit PCM for the existing mixer. Keep natural short clauses and allow whole-message takes for urgent calls or awkward joins. Localize complete sequences as well as phrases.
- Let a lesson select phase, target, condition, minimum duration, clearing threshold, repeat interval, priority, expiry and an ordered phrase sequence. Configure corrections separately from observations. Being low alone is insufficient to prescribe power. Require a tested rule for the aircraft, energy state, trend and phase. Prefer the observation alone when uncertain.
- Evaluate on simulation time. Keep a bounded queue, speak one coaching message at a time, suppress duplicates and clear stale cues at phase changes. Recheck eligibility before each clause. A wave-off cancels routine guidance immediately. Pause with the simulation. Resume with saved lesson progress and cooldowns, then recompute current advice. Log delivered cues for debrief rather than reevaluating a replay.
- Implement timing, interruption and audio mixing in native code. Preload the active vocabulary within a memory budget. Provide independent speech volume, captions and mute. Validate missing clips, bad references and unsupported conditions before launch. Retain captions if audio is unavailable.
- First test a runway approach with recorded flight traces. Cover brief deviations, correction during a phrase, repeated threshold crossings, conflicting advice and go-around. Then reuse the controller on a moving carrier with a deck-relative glide path, lineup, wave-off and bolter. Verify intelligibility over engines in desktop and VR.

In World Editor, draw hover volumes, routes, search areas, runway zones and deck-relative corridors. Show live measurements, tolerances, trigger history and reasons an objective remains incomplete. Allow checkpoint starts and clearly separate author tests from scored attempts.

## 4. Link missions

Start with ordered prerequisites, retries and saved results. Add branches for remedial lessons and alternative assignments. Give each playthrough its own checkpoint so unrelated free flight cannot erase a course. Test duplicate completion, interrupted writes and campaign revisions.

- Helicopter school progresses from startup through hover, translation, approaches and precision landings to shipboard work.
- Naval qualification progresses from shore practice through launch, daylight traps, bolters and full patterns to night, crosswind and rough seas.

## 5. Add dynamic events

Schedule weather transitions, fuel warnings, failures and route activations through a bounded set of native actions. Define ordering, repeat rules and seeded randomness. Verify that resuming before or after a trigger never skips or repeats a one-shot action. Use a Hawaii search-and-rescue exercise to test variable search locations and changing conditions.

## 6. Persist selected consequences

Let authors choose which locations, vehicle conditions, inventories, resources and elapsed time carry over. Transfer objects by stable identity across ground, air, sea and space transport. Test duplicate deliveries, inaccessible vehicles and recovery after failure. Use a lunar supply chain and a moving Pacific fleet as design examples.

## 7. Expand operations

Add autonomous participants, rendezvous, refueling, sling loads, rescue interactions and eventually combat objectives as the underlying simulation supports them. Expose real events from those systems. Keep mission logic outside the physics.

## Decisions to revisit

- Which aids and retries count toward qualification? Should a failed attempt always unlock practice?
- How much state should training reset versus an operational campaign?
- Should campaign time ever advance while closed? Default to frozen time.
- Consider rotating crash-recovery saves, named saves, thumbnails, physical-control matching and version migrations separately from campaign progression.
