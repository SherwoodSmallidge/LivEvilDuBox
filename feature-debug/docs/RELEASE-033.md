# LivEvilDuBox 0.3.3 — MIDI-first debug beta
Based on recovered Test3 development source (0.3.2), retaining the seven
approved artwork pages and VST UID LvDb. Test3 was newer than GitHub's
0.3.0 source archive; the older green workflow does not test this beta.

## Changes
- Learned Note On is consumed, and its matching release cannot accidentally
  trigger a newly inverted mapping. Other existing bindings still receive
  note releases. A subsequent Note On/Off pair operates normally.
- Relative CC switches use positive/negative direction as on/off; zero is
  ignored. Equal MIN/MAX CC ranges are thresholds and do not wait for pickup.
- Reset releases transient state and clears MIDI active-gate tracking.
- MIDI editor reinitializes table cache on state reload. A lone restored
  instance can restore its saved link flags; multiple peers keep live group
  flags. Retains backward-compatible 0.3.1 map chunk loading.
- 16 channels, 128 note/CC fields, adjustable MIN/MAX, inversion, saved maps.
  MIDI CC120/123 with value 0 retain their standard all-sound/all-notes-off
  panic meaning; these specific messages take priority over bindings.
- A stationary left scratch platter retains invisible horizontal drag and
  separate FWD/BACK touch buttons; actual MIDI controls tested both ways.
- New amber BPM lamp on every page, noninteractive; on for first 20% of a
  quarter note. Uses playing host PPQ if valid and following MPC tempo,
  otherwise pulses at effective local BPM.
- Corrected custom skin generator syntax and made re-skin idempotent.
  Enlarged MIDI row pick/reverse/cut touch targets to at least 48 px.

## Fresh checks (see logs)
- Native looper/performance/MIDI regression tests: PASS
- ASan/UBSan: PASS (LeakSanitizer disabled; no claim about leak detection)
- Desktop VST ABI: PASS note/CC learn, inverted gate and learn release,
  channel/range, row editing, CUT, save/load/chunk, both scratch directions,
  host-synced BPM lamp.
- Six native plugin instances: PASS independent loops and stop/restart one.
- SDK native/ARM32/ARM64 build: PASS. Actual generated TUI structural tests:
  PASS seven BPM lamps, static scratch, MIDI rows and target sizes.
- SDK package validation: zero errors, one MPC Sample knob mapping warning.
  MPC Sample is not the target device (MPC Live 1).
- Generic SDK host_sim: NOT fully green. Audio, block sizes, finite output,
  silence, in-place and teardown pass. State comparison includes volatile
  displays, momentary switches and editor state; it reports mismatches after
  chunk restore. Do not treat the whole simulator as passing. Dedicated MIDI
  map restore is tested, and the generic state differences need further review
  rather than masking them. No audio buffers are saved.
- Device still untested: MPC Live 1 firmware/loader compatibility, actual
  raw MIDI routing to insert VST, touch/Q-Link response, BPM lamp refresh,
  performance and memory budget, pitch-lock quality and real cross-instance
  timing. Host global tempo writeback is not supported by this SDK.

## Install
Use the MPC beta package on a spare card and blank project at low volume.
Copy the supplied VST2 Plugins folder to the location expected by your
Open MPC setup. Preserve your existing working plugin. Do not install two
versions with the same LvDb UID simultaneously. Start with one instance.
Page 7: select a page and function row, arm Learn, move a CC or play a note;
set CH, TYPE, NUMBER, MIN/MAX and REVERSE. Test hold/release, CUT, Save/Load,
then reload a project. Check forward and back scratch independently, and check
all seven pages for BPM display/lamp, Q-Link and touch response. Only expand
to six instances after single-instance stability.
