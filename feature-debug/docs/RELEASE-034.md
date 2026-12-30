# LivEvilDuBox 0.3.4 — state restoration correction

The generic MPC SDK host simulator compared all 256 parameters after rendering
two blocks. This conflates project state with momentary gestures, audio meters,
waveform, loop readouts and beat phase. These must reflect current audio and
transport rather than a saved project. Version 0.3.3 also had actual mapping
editor errors: loading a chunk reset Map Scroll, shifting visible row labels
and binding values; the editor used the old selection before rebuilding.

Changes:
- Preserve the restored page, selected function and valid scroll position.
- Rebuild the seven displayed rows and selected mapping from the decoded
  authoritative mapping bank; keep row names derived, including when a host
  writes to a row label. Discard writes to unused rows.
- Reset held input/output/loop mute, transport, effects, pitch, reverse,
  quarter, scratch, and editor actions on load. Do not replay a saved gesture.
  Reset the MIDI Learn session and live indicators. Ordinary knob and mode
  settings, active mappings and the independently saved mapping bank remain
  persistent. The original v1 extra chunk format remains readable.
- Do not save captured audio, or resume held/latched performance actions
  from project state. SET 1/2 snapshots are not serialized by this release.

New VST2 regression exercises fresh and same-instance reopen, all ordinary
knobs and modes, seven scrolled rows, actual reverse-range MIDI CC delivery,
both mapping banks, neutral held controls, and absence of saved audio.
The official generic simulator is not modified, and still fails the broad
all-parameters comparison because live values correctly change. Its
full diagnostic print (only print limit changed) was run at six seeds:
1, 2, 3, 42, 1234, 2026. No persistent-setting mismatches remained.
MPC Live hardware MIDI delivery, installation, and real-time performance still
require an on-device test. The SDK simulator notes that stock MPC does not
send MIDI to effects; actual Open MPC routing is not established by VST tests.
