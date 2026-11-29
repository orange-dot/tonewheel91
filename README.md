# tonewheel91

A standalone, component-modeled electromechanical tonewheel-organ instrument
in pure C23. Ninety-one always-running tonewheels behind a gear-ratio table, a
key-contact/busbar network with taper, loudness robbing and key click,
percussion, a vibrato/chorus scanner, stateful preamp drive, and a two-rotor
rotary speaker. Live-first: the primary driver is a Linux ALSA MIDI-in /
PCM-out loop; an offline Standard MIDI File renderer is the deterministic
test twin.

Status: M7 landed — wear, the structured deviations: per-wheel level
spread, tooth-profile harmonics, motion AM at each wheel's own rotation
rate, an asymmetric pickup nonlinearity, leakage structured by the
generator's bin/shaft layout (not the musical order), and a 60 Hz mains
line, all behind one `wear` knob. `wear = 0` is the idealized reference
and reproduces every pre-M7 render bit-for-bit — asserted against
pinned pre-M7 signatures in test.c and the recorded exhibit hashes;
the shipped default is 0.2 (tolerance effects exist on a factory-new
unit), so an idle organ now carries its ~-44 dB noise floor. Every
depth except the pickup's measured alpha is a [FOLK]/[decision] working
value (`docs/constants.md` secs 11.1/12.1/13.1) — the by-ear pass
against reference recordings owns them. Evidence: `docs/m7-evidence.md`
back through `docs/m1-evidence.md`. Post-M7 warmth pass: the preamp
drive kernel is now derived from a circuit-true triode reference
(`docs/warmth-evidence.md`; the rotary's 40 W ceiling keeps the M5 odd
kernel) — `make warmth` scores the stage against the reference,
`./build/exhibit_warmth render` bakes A/B wavs of the old vs derived
voice. Post-M7 depth pass: a key's nine contacts are now addressable by
**how far the key is held down**, not only by how fast it was struck
(`docs/depth-evidence.md`) — poly key pressure carries the travel,
nine make points with a break-below-make band, and the section 6.1
merge law folds the partial contact set with no new DSP. Depth also
corrected the percussion trigger, which now follows the 1' contact —
the sensing line the sources always described — instead of the note
event, with the 34 ms re-arm RC modeled so the sensing line's own
bounce cannot retrigger it. A half-press therefore fires no percussion,
and a held key's travel can fire it with no note event at all. That
moved the percussion-on baselines and nothing else: every
percussion-off signature, the M7 wear identity anchor included,
reproduces bit-for-bit.

ORG-PERF (2026-11-29, `docs/organ-perf-p2-20261129.md`): the generator
runs eight wheels per AVX2 vector beside a one-wheel reference engine with
the same bits, and the worst-case organ chain fell from about 1.35 M to
0.31 M cycles per 128-frame block (about 4 % of the deadline), with every
pinned signature unchanged.

A second instrument shares the repo and the kernels: **ep73**, a tine
electric piano (`docs/piano-backlog.md`). It is a sibling core, not a
framework — 73 struck voices of three clamped-free tine modes each, a
per-voice asymmetric pickup, and velocity that scales loudness and timbre
for the first time in this codebase. EP0 pins its constants
(`docs/ep-constants.md`), EP1 lands the voice bank offline
(`docs/ep1-evidence.md`), and EP2 adds dampers, the sustain pedal, panic,
the live `ep73` binary and an instrument switch on `render_midi`
(`docs/ep2-evidence.md`). Later passes add the pinned hammer voicing,
tremolo, shared drive stage, cabinet and per-note condition model. No organ
core translation unit depends on the EP core, the instrument switch defaults
to the organ, and the organ's pinned signatures — the whole-song render
hashes included — reproduce bit-for-bit.

    ./install-deps.sh   # Fedora: install the build dependencies (asks for sudo)
    make test      # core, hosted-boundary and MIDI-dispatch checks
    make LTO=0 test     # the same without link-time optimization (default LTO=1)
    make prepare-ma2-7  # build digital pool tests/exhibit/benchmark; no measurement
    make check-ma3-1 # dry Mamut MIDI/SMF twins and renderer CLI checks
    make check-ma3-2 # shared effects, wet MIDI twins, bypass and tail checks
    make audition-ma3-2 # short Tepih/Granica dry/chorus/reverb/wet WAVs
    make check-rk1   # Mamut insert rack (EQ, utility) gates; docs/ma-rack-rk1.md
    make check-rk2   # its chorus, reverb, delay, saturator, compressor; docs/ma-rack-rk2.md
    make check-rk3   # its modulation bus into the rack and the voice (RK3, RK3b); docs/ma-rack-rk3.md, docs/ma-rack-rk3b.md
    make check-ma-vco  # circuit-derived oscillator pitch against the SPICE study; docs/ma-vco-plan.md
    make check-ma-vco-shape  # circuit-derived triangle, saw bow and triangle shapers; docs/ma-vco-plan.md
    make check-ma-vco-couple # two oscillator cores on one supply (locking); docs/ma-vco4-spice.md
    make check-ma3-shows # new Blues/all-Mamut Hurt score checks; no audio
    make bench-ma  # five-card CPU/wall timing and pinned PCM checks (host only)
    make bench-organ  # organ chain cycles per 128-frame block; docs/organ-perf-plan.md
    make audition-ma2-4  # dry chord/unison comparison: character 0 / .20 / 1
    make audition-ma2-5  # one/three/five-card stereo and shared-body comparison
    make exhibit   # renders the evidence WAVs into build/
    make viz       # renders the evidence PNGs into docs/viz/
    make audition-ma1-5  # renders the provisional Mamut Analog listening WAVs
    make audition-ma1-6r # Mamut sine / Tepih / Lead / Dubina WAV evidence
    make audition-ma1-7  # output body / DC blocker / safety A/B WAVs
    make audition-ma2-dig # Raster digital source / Prizma hybrid listening WAV
    make audition-ma2-bcs # Granica nonlinear-feedback listening WAV
    make audition-ma-blues # hosted F#-minor Blade Runner Blues performance study
    make audition-ma-hurt-organ # local Hurt MIDIs: full Mamut vocal, wet organ
    make audition-organ-hurt # organ only: two manuals and bass pedals
    make check-ma-chopin # free Mamut-only Chopin interpretation; no audio
    make audition-ma-architecture-preview # original ten-line 180 s preview
    make audition-ma-architecture # explicit full 960 s audition (not in tests)
    make           # also builds the live driver

    ./build/tw91 -d hw:CARD=AG06AG03 -e 4      # demo chord on the rig
    ./build/tw91 -d hw:CARD=AG06AG03 -m hw:X,Y,Z   # live: amidi -l
                   # poly key pressure (0xA0) = per-note key depth:
                   #   how far the key is held, 0..127 over the travel,
                   #   deciding how many of its nine contacts are made
                   # CC11 swell, CC70..78 drawbars, CC120/123 panic,
                   # CC80..83 percussion (on/off, 2nd/3rd, fast/slow, soft/normal)
                   # CC84 vibrato/chorus (value/19: off, V1..V3, C1..C3)
                   # CC85 drive (value/127)
                   # CC86 rotary mode (value/32: bypass, chorale, tremolo, brake)
                   # CC87 rotary speed switch (chorale/tremolo), CC88 balance,
                   # CC89 width, CC90 rotary drive
                   # -r rate -p period -n periods -g gain
                   # -2 two-manual touch-surface protocol: notes and key
                   #    depth on ch1+ch2 merge onto the one manual; CCs are
                   #    honored on ch1 only

    ./build/ep73 -d hw:CARD=AG06AG03 -e 4       # the electric piano
                   # notes 28..100, velocity -> loudness and timbre
                   # CC64 sustain pedal, CC120/123 panic
                   # CC85 drive, CC91 tremolo, CC92 cabinet, CC93 condition
    ./build/render_midi -I ep73 ...             # its offline twin

    ./build/render_midi -I mamutanalog --patch Tepih --voice-limit 32 \
        --unison 1 -t 4 -o build/mamut-dry.wav input.mid
                   # dry by default; optional --chorus-mix .30 --reverb-mix .25
                   # optional --detune, --seed, --block-frames
                   # optional --rack patch.mapatch: its insert rack (EQ, utility,
                   #   chorus, reverb, delay, saturator, compressor) and, from
                   #   version 10, the rack's modulation bus
                   # global direct CCs, per-channel sustain/expression;
                   # macros CC109..113; CC114 unison changes are ignored;
                   # CC116..119 the bus's four knobs

    ./build/patchlab --list                     # Mamut Analog patch bank
    ./build/patchlab --dump Dubina              # canonical .mapatch text
    ./build/patchlab --render Dubina build/dubina.wav
    ./build/patchlab --render Raster build/raster.wav
    ./build/patchlab --render Granica build/granica.wav
    ./build/exhibit_ma_blues # writes build/ma_blade_runner_blues_expanded.wav
    ./build/exhibit_ma_blues_panic
                   # MA2-2 banks -> build/ma_blade_runner_blues_panic.wav
    ./build/render_ma_architecture -d 180 \
        -o build/mamut_architecture_180s.wav
    ./build/patchlab -d hw:CARD=AG06AG03 -m hw:X,Y,Z --patch Tepih
                   # ANSI/termios editor; arrows edit, p/P changes patch,
                   # zsxdcvgbhnjm, plays C3..C4, space panics, q quits
                   # MIDI: notes, bend, channel/poly pressure, mod wheel;
                   # CC16..20 edit the five Mamut macros

The MA2-7 digital Mamut pool reserves 64 slots with a default limit of 32.
Implementation, test, host measurement and listening evidence are in
[docs/ma2-7-pool.md](docs/ma2-7-pool.md). Existing five-card arrangements
retain their reference behavior.
MA3-1 adds the dry pool-backed MIDI renderer; controls and verification are in
[docs/ma3-1-hosted.md](docs/ma3-1-hosted.md). The pool limit is a configuration
choice, not a realtime capacity guarantee.
MA3-2 adds shared fixed-buffer chorus/reverb, controlled by CC107/108 or CLI;
[docs/ma3-2-effects.md](docs/ma3-2-effects.md) records the controls, bypass
contract and short listening pairs. Since RK2 both are blocks of the insert
rack, beside a delay, a saturator and a compressor
([docs/ma-rack-rk2.md](docs/ma-rack-rk2.md)); RK3 adds a modulation bus whose
routes move the rack's parameters ([docs/ma-rack-rk3.md](docs/ma-rack-rk3.md)),
and RK3b lets the same routes move the voice's controls
([docs/ma-rack-rk3b.md](docs/ma-rack-rk3b.md)).
New full-length pool/effects versions of Blues and all-Mamut Hurt are prepared
in [docs/ma3-musical-exhibits.md](docs/ma3-musical-exhibits.md). Rendering is
explicit; the current handoff stops before audio generation.

## Layout

The free Mamut-only Chopin Op. 28 No. 4 exhibit is prepared for rendering;
see [docs/ma-chopin.md](docs/ma-chopin.md). Its default run checks the score;
audio synthesis requires the explicit `--render` switch.

The organ-only Hurt interpretation for two hands and pedals, including
three-part MIDI export, is documented in [docs/organ-hurt.md](docs/organ-hurt.md).

The current Hurt exhibit, with the full vocal MIDI line on Mamut and wet
organ, is ready for its next render; see [docs/ma-hurt-vocal.md](docs/ma-hurt-vocal.md).
The preceding wet-organ take is documented in [docs/ma-hurt-organ.md](docs/ma-hurt-organ.md).
The earlier Mamut-only listening evidence remains in
[docs/ma-hurt-dark.md](docs/ma-hurt-dark.md).

    src/     freestanding core (no OS, no libm, no allocation): generator,
             contacts, percussion, vibrato/chorus scanner, preamp drive,
             rotary speaker, MIDI byte parser; and the ep73 struck-voice
             bank, which includes the organ's header for the shared kernels
             and is included by nothing in the organ
    driver/  hosted layer: WAV and PNG writers, offline exhibits, Patchlab,
             strict .mapatch file I/O, and
             render_midi (SMF in -> stereo WAV out, the live driver's
             deterministic twin for whole songs; renders logged in
             docs/renders.md); the Linux ALSA live driver (the one
             permitted dependency: libasound)
    test/    assert-based core, hosted-boundary and MIDI-dispatch tests;
             two-run FNV-64 render-signature determinism; SMF fuzz entrypoint
    docs/    design notes, pinned constants, per-milestone evidence

## Policy

- The core takes no third-party code; drivers may link platform libraries
  when a real capability demands it. libc and POSIX getopt are standard, not
  dependencies. See `docs/design.md` for the full policy.

## Targets

The supported instrument target is the current x86-64 Linux/ALSA host.
x86-64 builds require AVX2 and FMA (`-march=x86-64-v3`: Haswell, 2013, or
later). Mamut Analog fuses multiply-adds only where its source says so
(`docs/ma3-fma-20261109.md`).

## License

MIT — see [LICENSE](LICENSE). Free to use, modify, and distribute, including
commercially, with attribution.
