# LivEvilDuBox 0.3.7 — tempo-pulsing VU meters

Both VU meter faces now gently swell in amber intensity once per quarter
note on all seven pages. The glow peaks on each beat, fades at the midpoint
and rises again. In host-follow mode it uses valid running MPC PPQ; when
stopped or host phase is unavailable it free-runs at the effective BPM.
The original small BPM LED is unchanged. The independent L/R needles retain
their audio peak mapping and are rendered above the 17-frame face animation.
No audio gain, looper, MIDI learn target, snapshot, or scratch function changed.
The former nonautomatable, unused stationary vinyl visual slot (118) now
drives VU backlight, retaining its ID and the 256-parameter ABI. No existing
control ordinals are moved. The tremolo knob's printed label uses sine —
square symbols; the control remains named Wave Shape for MIDI and automation.

The real VST regression checks host PPQ at 60/120/175/240 BPM, local/free-run,
silence, independent audio needles, exact pass-through audio and unchanged
parameter count. The skin test checks layered, noninteractive meter faces
and needles on each of the seven actual generated TUI tabs. The physical MPC
Live 1 UI animation frame rate and physical MIDI routing still require a
hardware check.

## Verification
- Portable core and MIDI regression tests: pass.
- All 20 native VST regression runs (five tests, four sample rates): pass.
- Corrected synchronous SDK simulator: 12/12 cases, 20 assertions each.
- Stock SDK simulator retains the known post-render live-readout comparison
  mismatch; this is not reported as a stock-simulator pass.
- Six-instance loop separation and unload: pass.
- All seven actual TUI skin tabs: pass.
- ARM32 and ARM64 SDK builds and validator: zero errors; one existing MPC
  Sample knob-label warning (not the target MPC Live).
- Source commit: 023fb715dd34402395695eb5a9b3c81cb91e9e33
  (vu-glow-0.3.7 branch).
- Address/undefined-behavior sanitizers: portable suite and new visual
  check at all four sample rates passed (leak detection disabled).

### Artwork-label revision
All three Mod FX time/rate controls now have a quarter-note pictogram, with
the original Phaser Timing, Trem Rate and Chorus Time handles unchanged.
The note is a label and does not restrict the rate to quarter notes. This
skin-only change reuses the validated 0.3.7 ARM binaries. Full-art validator
and every skin check passed. GitHub source commit:
6b5f3e752c6bfedce22ff31baea00983bcd25e3a.

### Time FX matching quarter-note labels
Echo and Reverse Echo now use quarter-note pictograms above the existing
timing readouts. Both original timing knobs, readouts and MIDI handles are
unchanged. Reverb DECAY is unchanged. All seven actual skin tabs and the
SDK validator passed; the previously tested ARM binaries are unchanged.
