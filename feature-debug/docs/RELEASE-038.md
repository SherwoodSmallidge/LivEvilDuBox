# LivEvilDuBox 0.3.8 — Timing readouts and recoverable STOP/CLEAR

- TIME FX: Echo and Reverse Echo have quarter-note labels with the existing live timing readouts.
- MOD FX: Phaser and Tremolo show the live musical timing; Chorus/Flange displays the actual continuous modulation speed (0.05–3 Hz within each knob half). Amber-on-black boxes are above their controls. The previous sine–square symbol and all underlying MIDI targets remain unchanged.
- STOP: first press stops; another press within 300 ms clears. Release is not a tap. A slow second press stops without clearing. Play, history restoration, direct stop, reset and link release cancel stale tap sequences.
- CLEAR LOOP and double-STOP both retain the most recently erased audio in the existing undo bank. UNDO restores it stopped, ready for PLAY; REDO clears again. Repeated clears of an empty loop do not erase recovery. Tempo-sync length is retained. A new recording or edit can replace the one-level undo history; audio is not saved/recalled across project reloads.

No new audio buffers, parameters, or MIDI function ordinals. The existing chorus rate formula is shared by the DSP and display without changing the control's mapping.
