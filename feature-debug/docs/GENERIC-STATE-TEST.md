# SDK generic simulator state round-trip (v0.3.4)

The unmodified SDK generic simulator checks after processing two audio blocks.
It therefore expects live VU/peak meters, waveform, beat phase, and momentary
buttons to be identical to the saved readings. This is not a valid state
contract for a real-time audio plugin. Do not freeze the display or replay
held transport/scratch commands to satisfy this expectation.

The companion runner builds two editions of the same SDK generic simulator.
The stock source is untouched. The only change in the second edition is to
move the post-load render after the existing parameter comparison and exact
chunk comparison. No exclusions, changed tolerances, disabled assertions,
changed seed, or success-code overrides. The render is still performed.
A separate real VST2 post-render regression then checks persistent settings,
MIDI mapping and safe release of transient actions.

Run against the native plugin:

    bash scripts/test_generic_state.sh /path/to/sdk /path/to/native.so

The stock simulator's raw failures are preserved in build/generic-state.
The corrected test requires all 256 parameters and the byte-identical chunk
to pass at every one of six seeds. It also requires the independent
post-render regression to pass. This is not a claim that the unmodified
upstream test passes. Plugin binaries are unchanged from 0.3.4.
