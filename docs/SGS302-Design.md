# SGS 302 Design — Quad Function Generator

Build-ready design for the first SGS module, based on the Model 281e specification in the workspace guidelines (`Buchla Modulation Design Spec.md`, Model 281e section) plus every owner decision locked during co-design on 2026-12-11. Items labelled **clone decision** are deliberate inventions or interpretations where the hardware sources are silent; they are part of this design and must be implemented as written.

## 1. Identity and packaging

- Module spoken name: **SGS 302**. Description field subtitle: "Quad Function Generator — four trapezoid function generators in two pairs, in the Buchla 281e manner."
- Plugin slug: `SGS302`. Brand: Warrior Audio Labs. Test build file: `SGS302-mac-arm64.vcvplugin` (plain name, no version/build number).
- Package lives in `SGS Buchla-style Modules/SGS302/` inside the central project folder. One module per package; no other SGS modules in this package.
- Monophonic per channel. If a polyphonic cable arrives at any input, only channel 1 is used (`getVoltage(0)`).

## 2. Panel

- Size: **28HP wide (420 px) × standard Rack height (380 px)**.
- Layout: two-by-two quadrants. A top-left, B top-right (pair 1), C bottom-left, D bottom-right (pair 2). Quadrant origins: A (0,0), B (210,0), C (0,190), D (210,190).
- Per-quadrant control centres (add quadrant origin):
  - Mode switch (CKSS): (34, 34). Manual Gate switch (CKSS): (176, 34).
  - Attack Time knob (RoundBlackKnob): (56, 74). Attack CV Attenuverter (RoundBlackKnob): (154, 74).
  - Decay Time knob: (56, 110). Decay CV Attenuverter: (154, 110).
  - Input jacks (PJ301MPort) at y=142: Attack CV x=32, Decay CV x=82, Cycle Gate x=132, Trigger/Gate x=182.
  - Output jacks at y=170: CV Output x=56, End of Decay Pulse Output x=154.
- Pair controls (global coordinates): Pair A/B Quadrature switch (CKSS) at (210, 52), Pair A/B OR Output (PJ301MPort) at (210, 86). Pair C/D Quadrature switch at (210, 242), Pair C/D OR Output at (210, 276).
- Screws: standard four corners.
- SVG artwork (`res/SGS302.svg`, 420×380): dark panel; title "SGS 302" top-centre; subtitle "Quad Function Generator" small under the title; channel letters A/B/C/D at their quadrant corners; small static labels beside each control row (Mode, Manual, Attack, Decay, CV, Cycle, Trigger, Out, Pulse, Quadrature, OR). All text must sit inside the panel. The artwork is secondary: nothing important may exist only in the artwork.

Widget **creation order is the tab order** and must not follow raw coordinates. Creation order is exactly the order in §4.

## 3. Signal summary

Each channel is a trapezoid contour generator producing a 0–10 V CV. Attack and decay are fixed slew rates (10 V per set time), linear ramps (**clone decision**, matching analogue trapezoid behaviour). Peak is exactly 10 V, floor exactly 0 V.

Modes per channel (switch): **Transient** (AD envelope), **Sustained** (attack, hold while gate high, decay on release), **Cyclic** (repeating attack/decay while cycling enabled).

## 4. Tab order (creation order, exact)

For each channel A, B, C, D in that order — grouped as Mode switch; Attack Time knob; Attack CV input port; Attack CV attenuverter; Decay Time knob; Decay CV input port; Decay CV attenuverter; Cycle Gate input port; Trigger/Gate input port; Manual Gate switch; CV Output port; End of Decay Pulse Output port — then the pair block after B and after D: Quadrature switch, OR Output port.

Total tab stops: 52 (26 parameters, 16 inputs, 10 outputs).

## 5. Parameters (IDs are build contract)

Channel parameter blocks are **not** contiguous because the pair Quadrature parameter sits between the pairs. Use these explicit IDs and helper functions; do not compute channel blocks as `channel * stride`.

Field offsets within a channel block: Mode=0, AttackTime=1, AttackAtten=2, DecayTime=3, DecayAtten=4, ManualGate=5.

- Channel base: A=0, B=6, C=13, D=19. Helper: `channelParam(ch, field) = (ch < 2 ? ch * 6 : 13 + (ch - 2) * 6) + field`.
- Pair Quadrature: A/B=12, C/D=25. Helper: `pairParam(pair) = pair == 0 ? 12 : 25`.
- `PARAMS_LEN = 26`.

| Field | Widget | Range | Default | Display / quantity | Randomize |
|---|---|---|---|---|---|
| Mode | CKSS switch | 0–2: Transient, Sustained, Cyclic | 0 Transient | Switch labels spoken | **Off** (`randomizeEnabled=false`) |
| Attack Time | RoundBlackKnob | normalised 0–1, logarithmic (see §7) | 5 ms | Custom log quantity, ms/s; effective value while CV patched | On |
| Attack CV Attenuverter | RoundBlackKnob | −1 to +1 | +1 (full positive) | Percent −100% to +100% | On |
| Decay Time | RoundBlackKnob | normalised 0–1, logarithmic | 200 ms | Custom log quantity, ms/s; effective value while CV patched | On |
| Decay CV Attenuverter | RoundBlackKnob | −1 to +1 | +1 | Percent −100% to +100% | On |
| Manual Gate | CKSS switch | 0–1: Off, On | 0 Off | Switch labels spoken | **Off** |
| Quadrature (pair) | CKSS switch | 0–1: Off, On | 0 Off | Switch labels spoken | **Off** |

Parameter names (exact pattern, channel letter varies): "Channel A mode", "Channel A attack time", "Channel A attack CV attenuverter", "Channel A decay time", "Channel A decay CV attenuverter", "Channel A manual gate", "Channels A and B quadrature", and equivalents for B, C, D and pair C/D.

## 6. Ports (IDs are build contract)

Inputs, four per channel in tab order: Attack CV = base+0, Decay CV = base+1, Cycle Gate = base+2, Trigger/Gate = base+3, where base = channel×4. `INPUTS_LEN = 16`.

Outputs: per channel CV = base+0, End of Decay Pulse = base+1 where base = channel×2, then pair OR interleaved in creation order but with these IDs: A CV 0, A Pulse 1, B CV 2, B Pulse 3, A/B OR 4, C CV 5, C Pulse 6, D CV 7, D Pulse 8, C/D OR 9. `OUTPUTS_LEN = 10`.

Port names (exact pattern): "Channel A attack CV input", "Channel A decay CV input", "Channel A cycle gate input", "Channel A trigger/gate input", "Channel A CV output", "Channel A end of decay pulse output", "Channels A and B OR output", and equivalents.

## 7. Time knobs, CV addition, and displays

- **Logarithmic taper (clone decision, locked):** knob normalised value `v ∈ [0,1]` maps to base seconds `t = 0.001 × 10000^v` (1 ms to 10 s, four decades). Defaults: Attack v = log10(5)/4 ≈ 0.1747 (5 ms); Decay v = log10(200)/4 ≈ 0.5752 (200 ms). `snapEnabled = false`.
- **Additive time CV (locked):** effective time = clamp(base + attenuverter × sanitised CV volts, 0.001, 20) seconds. The CV voltage is read as seconds at full attenuverter (+10 V adds 10 s). Negative products shorten. Effective range is therefore **1 ms to 20 s**. CV is clamped to −10…+10 V before scaling; non-finite CV reads as 0.
- Each channel stores `effAttackSec` and `effDecaySec` snapshots updated every sample in `process()`.
- Custom `LogTimeQuantity` (one class, channel derivation from `getParamId()` via the §5 mapping; identify Attack vs Decay by field offset 1 or 3):
  - `getDisplayValue()`: effective seconds if the corresponding CV input is connected (snapshot), else base seconds from the knob.
  - `getDisplayValueString()`: format seconds as milliseconds below 1 s, seconds at/above 1 s (`%.3g ms` / `%.3g s` style, e.g. "5 ms", "250 ms", "2.5 s").
  - `setDisplayValue(seconds)`: clamp to 0.001–10 s, set normalised value `log10(sec/0.001)/4`. Typed entry therefore sets the base knob; the display then shows the snapshot effective value while CV is patched.
- Delete/Backspace resets each knob to its documented default via Rack's default-value mechanism (Attack 5 ms, Decay 200 ms, attenuverters +100%).

## 8. Segment engine (shared pattern, built once, reused by SGS 313 later)

Implement the per-channel engine as a small header (`src/SegmentEngine.hpp`) with no Rack dependency so it can be unit-tested standalone: state (phase, voltage, peakPending), rates supplied per sample, and gate/trigger inputs supplied as booleans/events. The module glue owns ports, parameters, quadrature linkage, and outputs.

Phases: `Idle` (at 0 V), `Attack`, `Hold` (Sustained at peak), `Decay`.

Per sample, per channel, in pair order (A before B, C before D):

1. Compute snapshots: effective attack/decay times (§7), `extGate = sanitizef(Trigger/Gate) >= 1`, `manualGate = param > 0.5`, `gateLevel = extGate || manualGate`, `cycleEnabled = !CycleGate.connected || sanitizef(CycleGate) >= 1`.
2. Edge detection: `extEdge = extGate && !prevExt`, `manEdge = manualGate && !prevManual`. Update `prevExt/prevManual` every sample regardless of mode (no phantom edges after mode switches).
3. Phase logic (mode is read live; see §9 for switch semantics):
   - **Idle:** start Attack if (Transient and (extEdge or manEdge)) or (Sustained and gateLevel) or (Cyclic and cycleEnabled). Entering Attack from below peak sets `peakPending = true`.
   - **Attack:** if mode is Sustained and gateLevel is false, switch to Decay immediately without integrating (mid-attack release, §9). Otherwise integrate `voltage += (10 / effAttack) × dt`. On reaching ≥10 V: clamp to 10, fire the peak event (§10), clear `peakPending`, then next phase by current mode: Transient → Decay; Sustained → Hold if gateLevel else Decay; Cyclic → Decay.
   - **Hold:** if mode is not Sustained, go to Decay. Else if gateLevel is false, go to Decay.
   - **Decay:** if mode is Sustained and gateLevel is true, or mode is Transient and an edge fired this sample (extEdge or manEdge), enter Attack (`peakPending = true`) and integrate attack this sample. Otherwise integrate `voltage -= (10 / effDecay) × dt`. On reaching ≤0 V: clamp to 0, fire End of Decay pulse (1 ms), go to Idle. (Starts from Idle are evaluated next sample.)
4. Outputs: CV = clamp(voltage, 0, 10); pulse output = pulse generator state (10 V while active).

Fixed slew rates mean retriggering never jumps: a trigger during Decay reverses upward from the current voltage at the attack rate (Transient edge while in Decay enters Attack with `peakPending = true`). A trigger during Attack simply continues the climb.

## 9. Mode, gate, cycle, and manual interactions (all locked)

- **Mode switching takes effect at segment boundaries:** the mode is consulted at the peak, at zero, and continuously only for the Sustained gate level. Switching during Decay lets that decay finish to zero (with its pulse) unless the new mode is Sustained with gateLevel high, which resumes the climb. Switching to Transient or Cyclic during Hold decays immediately. Switching to Sustained during Attack with gateLevel low reverses into Decay at once (mid-attack release rule).
- **Sustained gate release mid-attack reverses into Decay from the current voltage** (locked). The combined gate is external OR manual; release means both low. Re-asserting either source during that Decay resumes the climb and holds at the peak.
- **Transient:** independent rising edges fire — external edge or manual edge, whichever occurs. The other source being already high does not block a fire. Gate *level* after the edge is irrelevant.
- **Sustained:** level-driven. Attack while gateLevel is high, Hold at peak while high, Decay when low, from any phase.
- **Cyclic:** external trigger edges and the Manual Gate are ignored. Cycling is governed solely by `cycleEnabled`, reassessed when a decay reaches zero: enabled (unpatched, or ≥1 V) starts the next attack; disabled stops at zero after that cycle's pulse. The one exception is Quadrature linkage into a Cyclic follower (§10).
- **Manual Gate toggle (clone addition replacing the hardware momentary button, locked):** latching CKSS switch, default Off, wired in parallel with the Trigger/Gate input per the rules above. In Cyclic it does nothing.

## 10. Quadrature and OR (locked)

Pairs are (A,B) and (C,D); linkage is one-way, leader to follower (A→B, C→D). There is no B→A linkage.

- **Peak event:** when a leader channel that entered Attack from below peak (`peakPending`) reaches 10 V, if its pair Quadrature switch is On **at that sample**, its follower receives a trigger. Judged at the peak, not at the leader's trigger (locked). Switching Quadrature off before the peak cancels the event; switching it on during the climb enables it; switching it on while the leader already sits at Hold does nothing until the next climb to the peak.
- **Follower response:** the follower enters Attack from its current voltage (retrigger rules of §8), regardless of whether the follower was manually started earlier — the peak event is not cancelled by an earlier manual start (locked). If the follower is in Cyclic mode, the linkage applies **only while the follower's cycling is enabled** (Cycle Gate unpatched or ≥1 V); with a patched low Cycle Gate the follower stays stopped (locked safeguard). A Cyclic follower ignores external/manual triggers as usual; the linkage is the sole exception.
- **No stacking/cancellation bookkeeping beyond the peak event:** a leader retrigger during Attack still produces exactly one peak event for that climb. A Sustained leader released before its peak produces none.
- **OR output:** `max(leader voltage, follower voltage)` per sample, clamped 0–10 V, independent of mode and Quadrature switch state.

## 11. Defaults, reset, randomize, load

- New module defaults: every channel Transient, Attack 5 ms, Decay 200 ms, both attenuverters +100%, Manual Gate Off; both Quadrature switches Off. These are clone defaults (documented factory settings for the hardware are not published).
- `onReset`: Rack restores parameter defaults; the module additionally resets every channel to Idle at 0 V, clears `peakPending`, clears edge-detector history, and resets pulse generators. No end-of-decay pulses are fired by reset. Outputs read 0 V from the next sample.
- On patch load, channels start Idle at 0 V; Cyclic channels with cycling enabled begin their first attack once audio processes.
- Randomize: Attack/Decay knobs and attenuverters randomize (normalised log-uniform times); Mode, Manual Gate, and Quadrature switches have `randomizeEnabled = false`.
- No `dataToJson` override is needed: all state is parameters. (If a future revision adds stored state, it must be added with clamped JSON load per the build checklist.)

## 12. Factory presets (six, locked set)

Preset files live in `presets/SGS302/*.vcvpreset` (Rack module-preset format: `plugin`, `model`, `version`, `params` array of `{id, value}` in §5 ID order, `data` object). Generate them with a small script from this table at build time and validate the JSON. Common to all presets: every Manual Gate Off, every attenuverter +100%, Quadrature Off unless stated. Times below are base knob seconds (build converts to normalised log values).

| Preset | A | B | C | D | Quadrature |
|---|---|---|---|---|---|
| Percussive | Transient 1 ms / 120 ms | same | same | same | Off |
| Swell | Sustained 800 ms / 1500 ms | same | same | same | Off |
| Looping pulser | Cyclic 1 ms / 500 ms | same | same | same | Off |
| Slow modulation | Cyclic 1 s / 1 s | same | same | same | Off |
| Fast modulation | Cyclic 5 ms / 5 ms | same | same | same | Off |
| Quadrature demonstration | Cyclic 300 ms / 300 ms | Cyclic 300 ms / 300 ms | Transient 5 ms / 200 ms | Transient 5 ms / 200 ms | A/B On, C/D Off |

Preset titles are working labels from this table; final preset file names follow the same descriptive titles unless renamed during the naming pass.

## 13. Package file structure (build contract)

```
SGS302/
  Makefile                  (RACK_DIR ?= $(HOME)/Rack-SDK, SOURCES, DISTRIBUTABLES += res presets)
  plugin.json               (slug SGS302, name "SGS 302", brand Warrior Audio Labs, version 2.0.0, license GPL-3.0-or-later, one module entry)
  src/plugin.cpp            (pluginInstance, init() registers modelSGS302)
  src/SGS302.cpp            (module + widget; configures §5/§6 exactly)
  src/SegmentEngine.hpp     (pure DSP state machine per §8, Rack-free)
  res/SGS302.svg            (420×380 panel per §2)
  presets/SGS302/*.vcvpreset (six files per §12)
```

Build: `make RACK_DIR="$HOME/Rack-SDK"`; package with `make dist`; test build copied plain-named to the owner's test-builds folder; clean install into the Rack plugin folder with hash verification — **only on owner go-ahead**.

## 14. Verification plan (build gates)

Per `docs/Build-Checklist.md`, plus SGS 302-specific engine tests (standalone harness against `SegmentEngine.hpp`, sample rate 48000 Hz, tolerance ±1 sample unless stated):

1. Transient: trigger → reaches 10 V at Attack time, back to 0 V after Decay, exactly one pulse at the zero crossing.
2. Retrigger during Decay at half voltage → climbs from there, peak after half the Attack time.
3. Sustained: gate held → Hold at 10 V indefinitely; release mid-attack at half voltage → Decay from half voltage, pulse at zero.
4. Cyclic unpatched: repeats continuously; Cycle Gate patched low mid-cycle → finishes that cycle, pulse fires, then silence at 0 V.
5. Cyclic ignores external/manual triggers (phase unchanged by edges).
6. Effective time: 6 s knob + 5 V at +100% Decay CV → 11 s effective decay (snapshot), display speaks effective value; negative CV to the 1 ms floor clamp.
7. Quadrature: leader peak triggers follower; Quadrature off before peak cancels; on during climb enables; follower manually started early still retriggers at leader peak; Cyclic follower with low Cycle Gate ignores linkage.
8. OR output equals the higher channel voltage at all times.
9. Static checks: 26 params / 16 inputs / 10 outputs configured once each and widgeted once each in §4 order; no duplicate names; label counts; no widget outside 420×380.
10. Compile clean + `-Wall -Wextra` syntax clean. Owner VoiceOver/ear test at build-cycle end (agent does not claim runtime testing).

## 15. Clone decisions and deviations summary

- Linear trapezoid ramps, exact 0–10 V span, OR = higher voltage (§8/§10; documented in the source spec as the clone-session choice).
- Additive time CV in seconds with 1 ms–20 s effective range and effective-value displays (§7).
- Logarithmic time-knob taper (clone addition for low-end usability; hardware taper unpublished).
- Manual **toggle** gate replacing the hardware momentary button (clone addition, locked), default Off.
- Quadrature as a peak-event linkage judged at the peak (§10; hardware internal linkage unpublished).
- Quadrature ignored by a Cyclic follower whose Cycle Gate is patched low (safeguard).
- Hardware shorting-bar connections to adjacent 292e inputs are **not** emulated as hidden routing; clones use explicit cables only.
- No MIDI, preset bus, or remote-enable behaviour; Rack ports and presets replace them.

## 16. Acceptance criteria

The module is complete when: the design above is implemented exactly; Gates 1–8 of `docs/Build-Checklist.md` pass; the six factory presets load and fully determine the documented sounds; SGS 302 is packaged plain-named and clean-installed with hash verification (on go-ahead); and the owner receives the plain-English completion report with runtime testing pending at build-cycle end.
