# Phylyps

Phylyps is the Vartio destruction box for macOS (VST3, AU): one mode, two
macro knobs, deliberately ugly in four curated ways. The counterweight to
Enforcement's warm tape murk.

Modes (MODE + AMOUNT + CHARACTER; TONE, MIX, OUTPUT are global):

- **CRUSH** — bit-depth reduction and sample-rate decimation. AMOUNT goes
  from 16 bits/no hold down to 1.5 bits/64-sample hold; CHARACTER jitters
  each hold period so the aliasing smears instead of whistling.
- **FOLD** — exact wavefolding (closed-form triangle fold, stable at any
  drive). AMOUNT is pre-gain into the folds; CHARACTER adds DC offset before
  folding for asymmetric, even-harmonic snarl (blocked after).
- **METAL** — three short feedback combs with in-loop damping. AMOUNT is
  feedback (up to ~5 s ring); CHARACTER spreads the tunings from unison ring
  to an inharmonic gamelan cluster. Anything percussive becomes struck metal.
- **STUTTER** — tempo-synced buffer repeat. CHARACTER picks the division
  (1/4 → 1/32); AMOUNT is the probability that a division slot replays the
  previous one. Decisions are hashed from the host timeline, so the same
  bars stutter the same way on every playback and render.

Mode switches crossfade (15 ms out/in). MIX 0 is a bit-exact passthrough.
Everything is deterministic and host-automatable.

## Build

Consumes DSP primitives from the sibling `enforcement` checkout:

```sh
cmake -S . -B build            # expects ../enforcement
cmake --build build -j
ctest --test-dir build --output-on-failure
```

Core-only: `cmake -S . -B build-core -DPHYLYPS_BUILD_PLUGIN=OFF`.
Install: copy `build/Phylyps_artefacts/VST3/Phylyps.vst3` to
`~/Library/Audio/Plug-Ins/VST3/` and the `.component` to
`~/Library/Audio/Plug-Ins/Components/`.

## Known limitations

- One mode at a time (serial chains of destruction = multiple instances).
- Stereo in/out only; no oversampling (CRUSH and FOLD alias — in this box
  that is the point, but know it is there).
- STUTTER free-runs on an internal clock when the host transport is stopped.

Design notes in [docs/architecture.md](docs/architecture.md).
