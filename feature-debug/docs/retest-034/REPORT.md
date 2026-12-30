# LivEvilDuBox 0.3.4 full retest — 2026-12-30

Retested actual native release and verified all 29 files in the installable
MPC ZIP are byte-identical to the previously built and validated package.
No plugin code or installation binaries changed.

- Native looper, FX, performance, MIDI regression tests: pass.
- AddressSanitizer and UndefinedBehaviorSanitizer, portable core: pass.
- Native VST2 MIDI and project state tests at 8, 44.1, 48, 96 kHz: 8/8 pass.
- Instrumented VST2 shared library and test executables: 8/8 pass at the
  same four sample rates; ASan/UBSan, with leak detection disabled.
- Corrected simulator: 6/6 default seeds and 6/6 extended 8-second tests
  (44.1–96 kHz, block sizes 64–1024, playing transport); each run 20
  passes, zero warnings/failures. Every chunk restored all 256 parameters
  and was byte-identical before processing. Stock simulator still reports
  its post-render comparison failures (logs retained, no claim of stock
  pass). The corrected test changes only when the comparison is done.
- Six real VST instances: pass. Six portable engines with all effects and
  scratch: 7.76–7.99% single-thread real-time budget on desktop test machine,
  not an estimate of MPC performance.
- Seven skins/Q-Links: pass, ARM32/64 package validator: zero errors, one
  MPC Sample knob-label warning. ZIP CRC and exact packaged file checks pass.

The expanded test initially failed on parameter 105 at 44.1 kHz. That
parameter is the live MIDI input indicator, not a persistent setting.
Corrected the test's classification, explicitly asserted neutral MIDI
activity on reload, and added actual HPF/LPF enable switch preservation.
After that correction all four sample rates pass, including instrumented VST.
The previously distributed source ZIP has the older test code; the GitHub
branch has the expanded test. This is a test-harness change, not a change to
the v0.3.4 plugin.

Not verified: MPC Live hardware installation, audio CPU/memory and direct
Open MPC MIDI routing. The SDK notes stock MPC does not send MIDI to effects.
SET 1/2 snapshots are still not serialized; no recorded loop audio saved by
design. Do not interpret a passing simulator as on-device verification.
