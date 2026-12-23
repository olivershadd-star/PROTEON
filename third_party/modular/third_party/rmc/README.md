# RMC7 TONE subset

Source: https://github.com/olivershadd-star/RMC7
Revision: 0d897157fe6123ecb15bae1a7b186b71beb07bb8
Author: Aniki Shad / ANKS Labs. AGPL-3.0-or-later; full text in ../../LICENSE.

Adapted 2026-12-08 for Modular 1.10: minimal ToneData/Track model; one native
voice per Modular voice; unison fixed to one; six original VA preset builders
from Core/Presets.cpp, without MFX; no drums, sequencer or full preset library.
Preset overrides: poly mode, no unison/portamento, bend range two semitones.
Native synthesis/filter/envelope code retained. Constant EQ coefficients cached
without changing calculations; EQ history and LFO increments reset on fresh
notes; deterministic per-source RNG seed exposed. Wavetable table warmup skipped
for this VA-only bank. Other oscillator code remains in the source but is not
exposed by this trial. Allocation happens in prepare(), outside rendering.
The WaveTableBank implementation is retained only to satisfy existing branches.

This is the author's independent synthesizer code, not Roland ZEN-Core.

## ZCR source — Modular 1.16.8

All 200 original dark-bank recipes from RMC7 revision
3ff4f52e24bba14481e61c678176edb82e0a433c are retained in ZcrRecipes.h,
with original names/order/categories and synthesis parameters. ZcrPresets.cpp
adapts the original buildSpec parser to the minimal ToneData model; MFX tokens
are retained for provenance but deliberately ignored. No MFX implementation is imported.
ToneEngine prepare accepts a bounded per-note capacity for preset unison (up to8);
the legacy one-voice default remains. Modular owns note allocation and rack processing.
Existing DSP equations and Modular EQ cache/reset adaptations are retained.
Tables and preset snapshots are prepared outside audio rendering; the bank is shared.
