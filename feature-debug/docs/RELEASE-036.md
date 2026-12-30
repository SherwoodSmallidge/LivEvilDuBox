# LivEvilDuBox 0.3.6 — sine-to-square Wave Shape

The Mod FX tremolo Depth knob has been replaced with **WAVE SHAPE** at
the same location. Turn fully left for sine, halfway for a 50/50 waveform
blend, fully right for square. The control is continuous, not stepped. MIX
sets how much of the amplitude modulation is heard. Full MIX and square
shape give the original on/off chop. RATE and PAN are unchanged.

All prior VST parameter and MIDI function ordinals remain unchanged, so
the old Depth MIDI assignment now targets Wave Shape. The internal ID
`tremdepth` is retained for compatibility; the old unused `tremshape` VST
parameter is non-automatable and hidden from all pages/MIDI targets.
Project extra-state format V3 migrates old V1/V2 projects and old FX snapshots
to square (their actual previous waveform), with full depth. A previous
reduced depth is not retained; use MIX to adjust the amount of modulation.
Current project and snapshot saves retain the exact shape value.

The approved Mod FX PNG is unchanged; a native label covers the old
printed DEPTH text, while the actual live knob reads SINE, percentage, or
SQUARE. The MIDI editor and host parameter list refer to Wave Shape.
No other visual page or FX knob was deliberately changed.

The test checks the audio amplitude against the sine, blend, and square
waveforms, MIX bypass, a real learned CC, project reload and both snapshot
slots. Older project chunks remain readable. Physical MPC Live and direct
Open MPC MIDI routing remain unverified. The stock SDK simulator still
compares live values after processing; the corrected test preserves all
parameter and chunk checks and runs before the post-load audio render.
