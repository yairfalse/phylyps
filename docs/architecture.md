# Architecture

Family pattern: pure C++20 core (`phylyps_core::Destructor`) tested without
JUCE; thin plugin wrapper; primitives from the sibling `enforcement` repo.

The design constraint is the pedal philosophy: MODE picks one destruction
algorithm, AMOUNT and CHARACTER are per-mode macros, and TONE/MIX/OUTPUT are
global. Six controls total; no per-mode parameter pages.

Per-mode notes (`src/core/Destructor.cpp`):

- **CRUSH** holds a quantized value for a hash-jittered number of samples.
  The hold counter is fractional so jittered periods accumulate exactly —
  partition-invariant by construction.
- **FOLD** uses the closed-form triangle fold (period-4 wrap) rather than
  iterative reflection: exact and bounded at any pre-gain. The original
  iterative version escaped its iteration cap at high drive — the core test
  caught it. DC from the CHARACTER offset is removed by a 10 Hz one-pole.
- **METAL** is three feedback combs (fixed 92 Hz base, CHARACTER spreads the
  ratios inharmonically) with a 5.2 kHz damping pole inside each loop and a
  saturator on the summed output. Feedback tops out around 0.99 — seconds of
  ring at full AMOUNT.
- **STUTTER** continuously records into a ring; each division slot decides,
  via `hash(seed, slotIndex)`, whether to replay the previous slot (a read
  exactly one division behind the write head). Timeline position comes from
  host PPQ per sample, so the pattern is identical across buffer partitions
  and renders — the same guarantee Endurance's probability hash makes.
- Mode switches fade the wet path down over 15 ms, swap, and fade back. The
  first process call after reset adopts the requested mode without a fade
  (nothing has sounded yet; the fade would swallow the first 15 ms — the
  METAL impulse test caught exactly this).

MIX is applied as `dry + (wet - dry) * mix`, which makes MIX 0 a bit-exact
passthrough (a core test asserts equality, not approximation).
