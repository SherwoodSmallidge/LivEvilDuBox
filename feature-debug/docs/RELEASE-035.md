# LivEvilDuBox 0.3.5 — persistent SET 1/2 and host MIDI Learn

- Hold SET 1 or SET 2 for three seconds to store the FX settings; tap to
  recall. Both independent slots are now saved in the VST project chunk
  and restored into a new or existing instance. The saved bank contains
  normalized FX/tonal controls and PRE routing, not audio, held actions,
  or effect latches. PRE is mirrored back to the host when recalled.
- Version 2 of the extra-state format still reads both previous version 1
  layouts (no snapshots); loading an older project clears stale SET slots.
  Snapshot data is validated before replacing either extra-state bank.
  All snapshot transfer words are lock-free 32-bit atomics; the audio
  thread never waits, allocates or locks to transfer a bank.
- Performance buttons are exposed as automatable VST parameters, allowing
  hosts that support effect parameter MIDI Learn to target them. MIDI
  editor commands, labels, and meters remain non-automatable. The internal
  note/CC learning engine remains unchanged and responds when the host
  supplies raw VST MIDI messages.

## MPC hardware MIDI test / fallback
The SDK documentation states stock MPC effects do not receive raw MIDI
events. The host-level MIDI Learn facility is an alternative path to insert
effect parameters; this does not establish raw MIDI delivery to the plugin.
On a blank MPC project, enable the controller's Global/Control/Track inputs
in MIDI/Sync. Load LivEvilDuBox as an insert, then use the MPC's own MIDI
Learn to map a continuous knob and a momentary button to plugin parameters.
Use a momentary mapping for hold actions. Test actual CC and note release
through Open MPC separately using the plugin's MIDI page and MIDI In light.
Save/reopen that project and verify mapping and SET recall. This needs
on-device verification; neither path is claimed to work on untested firmware.
Official references:
https://github.com/inmusic-software/mpc-plugin-builder-sdk/blob/main/docs/dsp-cookbook.md
https://support.akaipro.com/en/support/solutions/articles/69000858700-mpc-series-mapping-plugin-parameters-in-mpc-standalone-and-mpc-2-0-mpc-beats

The unchanged stock simulator compares runtime values after audio rendering
and still reports state mismatches for live/held controls. The repository's
corrected simulator preserves all checks, verifies state before rendering,
and separately tests persistence and transient release after processing.
No plugin-side hacks to freeze readouts have been used.
