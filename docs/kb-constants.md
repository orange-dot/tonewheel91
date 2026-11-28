# Keybed — pinned constants and numeric contracts (KB0)

Date: 2026-11-28. Owner: KB0 of `docs/keybed-plan.md`. A number used by the
keybed core or the keybed mode of Mamut Analog must occur here, or be an
ordinary integer loop or index bound.

Tags:

- **[REPO]** — an already-pinned `tonewheel91` kernel, constant or rule; the
  document and section are named.
- **[LIT]** — the form or the range comes from the cited work; the value
  used here is still a **[DECISION]** unless stated.
- **[DERIVED]** — computed here from pinned constants; the computation is
  shown.
- **[DECISION]** — a working value for this instrument, not a measured fact.
  Items still to be measured or judged by ear carry **open:** with the step
  that resolves them.

Sources. Operator-local copies are in `docs/externalDocs/keybed/` (untracked;
its `README.md` lists files, URLs and what could not be stored):

- **[EP-SM]** — the tine piano's service manual (1979), as pinned in
  `ep-constants.md`; tags are printed page numbers. Operator-local copy in
  `docs/externalDocs/`.
- **[GR-SVC]** — a concert-grand maker's published service reference on
  grand regulation (key dip, let-off, drop), read 2026-11-28. Secondary
  copy: a third-party reproduction; no factory touchweight figures are given
  there.
- **[ERW]** — an action-ratio gauge guide from a piano-supply vendor (read
  2026-11-28): one worked example of key dip, blow, let-off, drop and
  touchweight. It is an illustration, not a maker's specification.
- **[KTH]** — A. Askenfelt, E. Jansson, KTH lecture pages on piano action
  timing and its measurement (read 2026-11-28).
- **[MORO20]** — G. Moro, PhD thesis on continuous key sensing for
  expressive control on the tonewheel organ and digital keyboards, Queen
  Mary University of London, May 2020, ch. 3. Contains measurements of a
  serviced 1967 two-manual console of this repo's organ family. Page
  numbers are the thesis's printed numbers. Operator-local copy
  `Moro-2020-QMUL-PhD-Beyond-Key-Velocity-Continuous-Key-Sensing.pdf`
  (sha256 fd3c1f50...), downloaded 2026-11-28 from the authors' lab site.
  The NIME 2020 companion paper is beside it,
  `Moro-McPherson-NIME2020-Continuous-Keyboard-Sensing-Platform.pdf`
  (sha256 496f39da...).
- **[PYK]** — C. Pykett, web articles "The Physics of Organ Actions" (rev.
  2017) and "Touch Relief in Mechanical Actions" (rev. 2009), read
  2026-11-28. Pipe-organ mechanical actions.
- **[KBD]** — the musical-keyboard geometry consensus: octave span 164–165 mm,
  white keys ~23.5 mm and black keys ~13.7 mm wide at the base. From
  encyclopaedia text, corroborated by one independent page; key lengths vary
  by maker.

## 1. Units and coordinates

- SI units inside the core: m, s, kg, N [DECISION]. Scripts and patches use
  travel fractions and milliseconds.
- Key coordinate `y` is the downward displacement of the key at the finger
  point, from the **static rest position** under the balance load
  [DECISION]. Travel fraction `x = y / y_ref`.
- Nominal travel `y_ref = 10.16 mm`, the concert grand's factory key dip of
  0.400", allowed 0.390–0.420" (9.91–10.67 mm) [GR-SVC; DECISION, operator
  2026-11-28: concert-grand dimensions]. For comparison: the tine piano's
  dip is 3/8" ± 1/32", 8.73–10.32 mm ([EP-SM 4-1], "3/8" (9.525mm) is ideal"
  [EP-SM 10-1]), and the tonewheel organ's white key is 9–11 mm [MORO20].
- f32 throughout the core; at `y ≈ 10 mm` the f32 spacing is about 1 nm,
  against per-frame steps of about 20 µm at 1 m/s and 48 kHz [DERIVED].

## 2. Key mechanics

A hammer action with a free-flying hammer and gravity return, after the
concert grand [DECISION, operator 2026-11-28: "hoću ipak čekić akciju", the
hammer flies free, concert-grand weight]. There is no return spring.

- **Touchweight**, as a mass placed 10–12 mm from the key front: 54 g down
  and 24 g up, [ERW]'s regulated target. This splits into a balance weight
  `B = (54 + 24)/2 = 39 g` (0.383 N) and a friction `f = (54 − 24)/2 = 15 g`
  (0.147 N) [DERIVED]. The balance weight agrees with technicians' 37–38 g
  for a mid-compass grand key (forum practice).
- **Balance**: a constant downward-acting load of `B` at the finger point,
  the net moment of hammer, wippen and key leads under gravity. It is the
  same at every travel [DECISION].
- **Friction**: Karnopp stick–slip at the finger point [LIT: Karnopp 1985]:
  a slip force of `f = 0.147 N` against the motion, and stick while
  `|ẏ| < 0.1 mm/s` and the other forces stay within `f` [DECISION]. A finger
  resting below the downweight holds the key still instead of letting it
  creep.
- **Mass at the finger point**: the key, leads and wippen `m_k0 = 40 g`
  [DECISION; open: a real key]. With the hammer coupled, the key carries
  `m_h·R²` more (§2.1), so `m_c = 0.040 + 0.010·5.6² = 0.354 kg` [DERIVED].
  During the hammer's free flight only `m_k0` remains.
- Pivot loss: viscous `c_k = 0.3 N·s/m` on top of the friction [DECISION].
- Key geometry: concert-grand dimensions [DECISION, operator 2026-11-28],
  for the gesture library and for the later slide axis (KBD9):
  - octave span 164.5 mm; white key 23.5 mm wide at the front; black key
    13.7 mm wide [KBD];
  - playing length 145 mm for white keys and 95 mm for black keys, measured
    from the front edge [DECISION]. The sources disagree; an informal
    figure for grand keys is 135–145 mm, and the keyboard article gives
    150–165 mm;
  - black-key top 12.5 mm above the white-key top [DECISION; no source
    found];
  - finger point 11 mm from the key front, the middle of the 10–12 mm
    touchweight convention [ERW]. All masses and forces of this section are
    referred to it.
- Key profile and feel [DECISION, operator 2026-11-28: "dirke bez zuba, kao
  orguljaska klavijatura"]:
  - **square front**: the key front drops straight, as on the organ's
    keyboard [MORO20 p. 28], with no overhanging lip;
  - **no step in the force**: no let-off button resistance, no damper-lift
    bump (the second notch a grand can show near half travel) and no
    pluck. The finger feels balance, friction, inertia and the felts. At
    let-off the hammer leaves; the key loses the hammer's inertia for the
    few milliseconds of flight, but no force step marks it. The damper is a
    threshold in the model, not a mechanism the finger meets.
- Felts, Hunt–Crossley form [LIT: Hunt and Crossley 1975]:
  `F = K·δ^α·(1 + μ·δ̇)`, with `δ` the felt compression, and the force clamped
  at `≥ 0`, so a felt never pulls. Its elastic potential is
  `K·δ^(α+1)/(α+1)`, which enters the passivity gate.
  - Bottom felt: begins 1 mm above the nominal bottom, at `y = 9.16 mm`
    (`x = 0.902`). `α_b = 2.5`. `K_b = 5 N / (1 mm)^2.5 = 1.581e8 N/m^2.5`,
    so that 5 N compresses it by 1 mm and the key reaches `x = 1.0`
    exactly [DECISION; DERIVED K and x]. `μ_b = 1.5 s/m`, a restitution
    near 0.5 at 0.5 m/s by the small-damping relation `e ≈ 1 − (2/3)·μ·v`
    [LIT form; DECISION value].
  - Top-stop felt: `α_t = 2.5`, `K_t = 5e8 N/m^2.5`, `μ_t = 1.0 s/m`
    [DECISION]. The balance load compresses it by `(B/K_t)^(1/α_t) =
    0.222 mm` [DERIVED]; this offset is absorbed into the rest position of
    §1.

### 2.1 Hammer

- Strike ratio `R = 5.6`: the hammer head moves 5.6 times as far as the key
  at a point 10 mm from the key front [LIT: US 8,865,989, "typical grand";
  ERW's worked example measures 5.7]. It is constant over the travel
  [DECISION].
- Hammer mass `m_h = 10 g` (strike weight, mid compass) [DECISION, within
  the range of the sources: a measured mid-range strike weight of 10.5 g at
  note 40 (forum), and 3.5 g to about 11 g across the compass (KTH lecture
  on hammers)]. One mass for every key in KB1; graded by register is open.
- Blow distance `z_s = 46 mm`, from rest to the string [LIT: KTH, "45–47
  mm"]. Let-off 1.5 mm below the string [ERW; GR-SVC allows 0.8–1.6 mm].
- **Coupled**: while the jack drives it, `z = R·y`; its inertia is lumped
  into the key (§2).
- **Let-off**, derived from the geometry: the key position at which the
  hammer reaches `z_s − 1.5 mm` is `y_lo = 44.5/5.6 = 7.946 mm`, i.e.
  `x = 0.782` [DERIVED]. The remaining 2.2 mm of key travel is
  after-touch.
- **Free flight**: from let-off the hammer moves under gravity alone, from
  `ż = R·ẏ`. It reaches the string only if `ż > sqrt(2·g·1.5 mm) =
  0.172 m/s`, i.e. a key speed above 0.031 m/s at let-off; it then strikes
  at `v_i = sqrt(ż² − 2·g·1.5 mm)` [DERIVED].
- **String contact** is an impulse, with no string model: the strike event
  carries `v_i`, and the hammer rebounds with `ż ← −0.4·ż` [DECISION].
- **Support and repetition**: after let-off the hammer cannot fall below
  the repetition support at `z = R·min(y, y_lo)`. Landing on it is
  inelastic, so it is caught and does not strike twice. Resting on the
  support, it moves with the key and its inertia is back on the key
  [DECISION]. The drop after let-off (1 mm in [ERW]) is not modeled.
- **Re-arm**: the jack resets when the key rises above `x = 0.60`. The next
  downward crossing of let-off then lets the hammer go again, from the
  height the support has carried it to (double escapement) [DECISION].
- Bottom-felt compression and stiffness [DERIVED from the values above]:

| Force | Compression | Local stiffness |
| --- | --- | --- |
| 0.6 N | 0.428 mm | 3.50 kN/m |
| 1 N | 0.525 mm | 4.76 kN/m |
| 2 N | 0.693 mm | 7.21 kN/m |
| 5 N | 1.000 mm | 12.50 kN/m |
| 10 N | 1.320 mm | 18.95 kN/m |

## 3. Finger

- Bone mass `m_f = 10 g` [DECISION].
- Muscle: PD towards the scripted target `z_ref`:
  `F_m = k_m·(z_ref − z_f) + c_m·(ż_ref − ż_f)`, with `k_m = 400 N/m` and
  `c_m = 2·0.7·sqrt(k_m·m_f) = 2.8 N·s/m`, damping ratio 0.7
  [DECISION; DERIVED c_m]. Gravity is not modeled; the dead travel of §5
  stands in for a resting hand.
- Fingertip pulp, between bone and key, pushing only, exponential stiffening
  [LIT form: Serina, Mote and Rempel 1997]:
  `F_p = A·(e^(δ/δ0) − 1) + c_p·δ̇`, clamped at `≥ 0`, with `A = 0.05 N`,
  `δ0 = 0.6 mm`, `c_p = 1.0 N·s/m` [DECISION]. The compression is capped at
  4 mm (39.2 N) as a numerical bound [DECISION]. The exponential is computed
  as `ma_exp2_approx(δ/(δ0·ln 2))` [REPO: `src/ma_internal.h`].

| Pulp compression | Force | Local stiffness |
| --- | --- | --- |
| 0.5 mm | 0.065 N | 0.19 kN/m |
| 1 mm | 0.215 N | 0.44 kN/m |
| 2 mm | 1.35 N | 2.34 kN/m |
| 3 mm | 7.37 N | 12.4 kN/m |
| 4 mm (cap) | 39.2 N | 65.5 kN/m |

- Tremor on `z_ref`: two sinusoids in the 8–12 Hz physiological band
  [LIT: Elble and Koller 1990], each with a slow deterministic phase walk.
  Default total amplitude 15 µm, i.e. 0.15 % of the travel
  [DECISION; open: KB4 by ear]. Script-settable from 0.
- Gesture targets: the gesture library converts a desired held travel `x`
  into `z_ref` through the static balance of balance weight, friction band,
  felt, pulp and muscle [DECISION]. Holding a key anywhere between the
  felts takes a finger force between 24 g and 54 g.

## 4. Integration and activity

- One semi-implicit (symplectic) Euler step per frame per active key
  [DECISION]: forces from the current positions and velocities, then the
  velocities, then the positions.
- Stability margin at the stiffest coupling: the pulp cap of 65.5 kN/m on
  the 10 g bone gives `ω = 2559 rad/s`, so `ωT = 0.058` at 44.1 kHz. The
  bottom felt at 10 N on the 40 g key, with the hammer in flight, gives
  `ω = 688 rad/s` and `ωT = 0.016`. The integrator's bound is `ωT < 2`
  [DERIVED].
- Hammer flight is integrated in the same step. Let-off, the string and the
  support landing are located within the frame by linear interpolation
  [DECISION].
- A key is **active** while a gesture is scheduled for it, or while
  `|y| > 1 µm` or `|ẏ| > 1e-5 m/s`. Inactive keys are not stepped and hold
  `y = ẏ = 0` exactly [DECISION]. The condition is deterministic, so
  sleeping does not break bit identity.
- Supported sample rates: 44.1 kHz and above [DECISION, following the 1 ms
  minimum stage time of `ma-constants.md` §7].

## 5. Travel zones and contacts

- Dead travel: 0 to 0.03 [DECISION, operator 2026-11-28].
- Six contacts, evenly spaced [DECISION, following the even spacing of
  `constants.md` §7.1]: make points
  `x_i = 0.03 + 0.084·i` for `i = 0..5`, i.e. 0.030, 0.114, 0.198, 0.282,
  0.366, 0.450. Spacing 0.084 (0.84 mm) [DERIVED].
- Hysteresis band `h`: a contact breaks at `x_i − h` [DECISION, operator
  2026-11-28]. Patch range `0..0.04` (below half the spacing, so every make
  point stays reachable from both sides), default 0.02 [DECISION; open: KB4
  by ear].
- Bounce on every make and break: at most 3 extra toggles within 2 ms, drawn
  from the deterministic generator [REPO: `constants.md` §7 and §16, M2
  shipped defaults].
- Re-arm `x = 0.60` [DECISION]; let-off `x = 0.782`, derived from the
  hammer geometry (§2.1); bottom felt from `x = 0.902` (§2).
- Damper: fully on at rest, fully lifted at `x = 0.30` (§7.2) [DECISION,
  operator 2026-11-28].
- How this compares with the acoustic and tine actions (context, not
  constraints):
  - **Let-off.** In a grand the jack escapes when the key is close to the
    bottom: "at about the same moment the key happens to reach its bottom
    position" [KTH]. The hammer then lets off 1/32–1/16" (0.8–1.6 mm) below
    the string [GR-SVC] out of a 45–47 mm blow [KTH], with [ERW]'s example
    at 1.5 mm let-off and 1 mm drop. The let-off here is derived from the
    same geometry (§2.1): 0.782, followed by 2.2 mm of travel that no
    longer feeds the hammer.
  - **Free throw.** The tine piano's "escapement" is the hammer-to-tine gap
    with the key down. It grows from 1/32–3/32" in the treble to 3/16–3/8"
    in the bass, and the manual describes it as the travel "after the
    energy imparted by the touch is no longer effective" [EP-SM 10-1].
    A per-register strike curve is not modeled here [DECISION; open: KB4
    by ear].
  - **Tonewheel-organ key** [MORO20 pp. 28–44]. This is the action closest
    to this keybed: unweighted, with a return spring on a metal shaft and
    square-front keys.
    - Travel: "The maximum displacement of the front of a white key is 9 mm"
      (p. 30), but 11 mm "from key at rest (0 mm) to key bottom" in the
      measurement figures (pp. 39–40). Black keys are about 6 mm (p. 44;
      the printed sentence repeats "white keys", an evident typo).
    - Mechanism: a felt on the shaft rests "about 2 mm above the contact
      pusher". The pusher sits about 3 cm from the pivot and moves about
      4 mm at full travel. It pushes nine stacked bronze springs against
      the busbars, acting as a "9-pole-single-throw switch".
    - Contact positions, key F5: 95 % of all contact closures fall between
      3.7 and 7.18 mm, i.e. 34–65 % of an 11 mm travel. Within one press,
      all nine close "within the space of about 1.5 mm". The order and
      spacing stay similar, but faster presses shift the whole pattern
      later in the travel, and the pattern differs from key to key. So
      "partial key presses cannot be used as an alternative to drawbar
      registration" (pp. 40–41).
    - Bounce: "early bounces", "usually less than 5 ms long", and "late
      bounces" 3 ms or more later, correlated with the key's rebound after
      key bottom (pp. 43–44). Black keys showed no late bounces.
    - Timing and speed: a press from rest to key bottom takes 35 ms
      (pressed touch) to 20 ms (struck touch), i.e. average speeds of 0.31
      and 0.55 m/s. Final speeds reach about 1 m/s for pressed white keys,
      and struck presses reach 1.4 m/s (pp. 40–44). The spring-loaded action
      "follows the finger more closely in its rebounds" than a weighted
      piano action (p. 40).
    - Player techniques the thesis names (pp. 30–31): progressive presses
      (harmonics enter one by one), partial presses for percussive
      unpitched sounds, and partly pressed inner keys of a chord.
  - What this keybed takes and what it changes:
    - The contact zone 3–45 % (4.2 mm) is wider and higher than the
      organ's ~1.5 mm cluster at 34–65 %. That is deliberate (KBD2): the
      even spread makes partial-press registration repeatable, which the
      organ itself does not give.
    - The 10 mm travel lies inside the organ's measured 9–11 mm.
    - The strike constants of §6 cover the measured 0.3–1.4 m/s range.
    - The organ's bounce constant (≤ 3 toggles within 2 ms [REPO]) is
      shorter than the measured early-bounce span of up to 5 ms; see §11.
  - **Pipe-organ mechanical action** [PYK], for scale: key dip about
    9–10 mm, an after-touch spring force of "about 75 gm" at the key, a
    suggested pluck of 60 g excluding the spring force, release times of
    about 50 ms, and design repetition rates of 8–10 notes per second.
    The pluck is a force peak at pallet opening: the key feels a toggle
    and not a smooth spring. This keybed has no such toggle (§2, key
    profile and feel).
  - **Damper.** In both actions the damper rests firmly on the string or
    tine. The tine piano's damper clears the tine by 3/8–1/2" (9.5–12.7 mm)
    with the key down [EP-SM 4-1, 10-1]. In a grand, technicians usually
    set the dampers to start lifting near half key travel, and uniform lift
    across keys matters more than the exact point (technicians' forum
    practice, no maker figure found); the damper is off "15 ms before the
    hammer strikes the string" in a forte staccato [KTH]. This keybed
    deliberately lifts its damper from the top instead (§7.2, operator
    2026-11-28), so that the swell and the damping of a ringing tone sit
    above the organ registration.

## 6. Strike

- A strike fires when the free hammer meets the string (§2.1), on the frame
  of contact. Its speed is the impact speed `v_i`, not the key speed, so
  how the finger accelerates the key up to let-off counts, not only the
  average speed. [MORO20 pp. 39–40] shows two touches with nearly the same
  average speed but final speeds of 0.93 and 0.45 m/s.
- Strength `S(v_i) = u/(1 + u)`, `u = max(0, v_i − v_min)/v_ref`, with
  `v_min = 0.3 m/s` and `v_ref = 2.0 m/s` [DECISION; open: KB4 by ear].
  The rational form avoids `libm`, as does `sqrt` through the repo's
  kernels; KB1 names the one it uses.
- Below a key speed of 0.031 m/s at let-off the hammer falls back before
  the string. With the dead zone, a key speed below 0.062 m/s at let-off
  gives no strike [DERIVED].
- MIDI-equivalent velocity for logs and for the filter-envelope amount:
  `clamp(round(127·S), 1, 127)` when a strike fires [DECISION].

| Key speed at let-off | Hammer speed | Impact speed | S | MIDI equivalent |
| --- | --- | --- | --- | --- |
| 0.030 m/s | 0.17 m/s | does not reach | 0 | — |
| 0.050 m/s | 0.28 m/s | 0.22 m/s | 0 | — |
| 0.100 m/s | 0.56 m/s | 0.53 m/s | 0.104 | 13 |
| 0.145 m/s | 0.81 m/s | 0.79 m/s | 0.198 | 25 |
| 0.300 m/s | 1.68 m/s | 1.67 m/s | 0.407 | 52 |
| 0.500 m/s | 2.80 m/s | 2.79 m/s | 0.555 | 70 |
| 0.806 m/s | 4.51 m/s | 4.51 m/s | 0.678 | 86 |
| 1.000 m/s | 5.60 m/s | 5.60 m/s | 0.726 | 92 |
| 1.330 m/s | 7.45 m/s | 7.45 m/s | 0.781 | 99 |

A constant finger force on the coupled key (mass 0.354 kg, against balance
and friction 0.530 N) reaches let-off in these times [DERIVED]:

| Finger force | Time to let-off | Key speed at let-off |
| --- | --- | --- |
| 1 N | 109 ms | 0.145 m/s |
| 3 N | 48 ms | 0.333 m/s |
| 15 N | 19.7 ms | 0.806 m/s |
| 40 N | 11.9 ms | 1.332 m/s |

For scale, the measured organ presses take 20–35 ms from rest to key bottom
[MORO20 p. 40].

## 7. Layer energy and damper

### 7.1 Rates

All times are T60, the time to fall by 60 dB, as in the Mamut ADSRs
[REPO: `ma-constants.md` §7]: a T60 of `T` is the rate `γ = ln(1000)/T`,
with `ln(1000) = 6.907755278982137`.

| Parameter | Default | Patch range |
| --- | --- | --- |
| Held attack `γa` (contact closed) | 3 ms | 1–50 ms |
| Held release `γr` (contact open, damper lifted) | 10 ms | 2–500 ms |
| Struck free decay `γs` | 4 s | 0.2–20 s |
| Struck damper at rest `Ds` | 150 ms | 20–1000 ms |
| Struck attack (`a` following `e`) | 2 ms | 0.5–20 ms |
| Strike gain `g` per layer | 1 | 0–1 |
| Reach `r` on held layers | 1 | 0–1 |

All rows are [DECISION]; the defaults are open for KB4 by ear. The reach
default of 1 is the operator's choice of 2026-11-28.

### 7.2 Damper shape

```text
L(x) = clamp(x / x_L, 0, 1)
d(x) = (1 − L)^p
```

The defaults are lift point `x_L = 0.30` and exponent `p = 4`, the steep
curve [DECISION, operator 2026-11-28: the damper is fully lifted at 30 % of
the travel from the top]. Patch ranges are `x_L` 0.20–0.45 and `p` 1–6.

A closed held layer settles at `1 / (1 + r·κ·d(x))`. With
`κ = (√2 − 1)/d(x_L/2) = 0.41421/0.5^4 = 6.6274`, a held layer is at
−3.01 dB at half the lift point, `x = 0.15` at the defaults, for any `x_L`
as long as `p = 4` [DERIVED]. `κ` is a constant; a patch that changes `p`
moves the −3 dB point instead of renormalizing it [DECISION].

### 7.3 Derived table (default patch, `r = 1`)

| x | d(x) | Held layer, closed | Struck T60 | Darkening |
| --- | --- | --- | --- | --- |
| 0.000 | 1.00000 | −17.65 dB | 0.145 s | −1.000 oct |
| 0.030 (K1) | 0.65610 | −14.56 dB | 0.216 s | −0.656 oct |
| 0.050 | 0.48225 | −12.46 dB | 0.289 s | −0.482 oct |
| 0.075 | 0.31641 | −9.82 dB | 0.424 s | −0.316 oct |
| 0.100 | 0.19753 | −7.27 dB | 0.638 s | −0.198 oct |
| 0.114 (K2) | 0.14776 | −5.93 dB | 0.810 s | −0.148 oct |
| 0.150 | 0.06250 | −3.01 dB | 1.500 s | −0.062 oct |
| 0.198 (K3) | 0.01336 | −0.74 dB | 2.949 s | −0.013 oct |
| 0.200 | 0.01235 | −0.68 dB | 3.009 s | −0.012 oct |
| 0.250 | 0.00077 | −0.04 dB | 3.919 s | −0.001 oct |
| 0.282 (K4) | 0.00001 | −0.00 dB | 3.999 s | −0.000 oct |
| ≥ 0.300 | 0 | 0 dB | 4.000 s | 0 |

A closed held layer is within 1 dB from `x = 0.190` and within 0.5 dB from
`x = 0.208` [DERIVED].

Struck T60 is `ln(1000)/(γs + Ds·d(x))`; at rest the damper and the free
decay add to 0.145 s. The held column is a closed contact's settled level;
the x = 0 row applies only when the band and tremor leave a contact closed at
rest. The darkening is `−k·d(x)` octaves with `k = 1` [DECISION; patch range
0–3 octaves; open: KB4 by ear].

### 7.4 Discretization

Each layer takes one exact one-pole step per frame with the rates held over
the frame [DECISION]:

```text
rate   = c·γa + (1 − c)·γr + r·κ·γa·d(x)        (held)
target = c·γa / rate
a     += (1 − 2^(−rate·T / ln 2))·(target − a)   via ma_exp2_approx
```

At the defaults the largest held rate is `γa·(1 + κ) = 2302.6·7.6274 =
17563 /s`. That is `rate·T = 0.398` at 44.1 kHz and 0.366 at 48 kHz, both
outside the 0.25 domain of `tw_one_pole_coeff` [REPO: `src/tonewheel.h`].
Hence the exact form (KBD12) [DERIVED].

Struck layers step `e` by its decay rate `γs + Ds·d(x)` the same way, and `a`
follows `e` with the struck attack. A strike sets `e ← e + g·S·(1 − e)`
[DECISION; open: KB4 by ear].

## 8. Voice level, mixer, filter and pressure

- `A = max_i a_i`; the mixer weight of source `i` is
  `authored_i · a_i / A`; the normalizer stays the authored
  `max(weights, 1)` [DECISION; REPO form: `ma-constants.md` §5]. The VCA
  multiplies by `A`. Below `A < 1e-6` the source gains are 0 [DECISION].
- Velocity gain is 1 in keybed mode [DECISION].
- Cutoff multiplier `2^(−k·d(x))` (§7.3), applied with the existing cutoff
  clamp [REPO: `ma-constants.md` §7].
- Pressure `p = clamp((F_b − 1.5 N)/(8 N − 1.5 N), 0, 1)` from the
  bottom-felt elastic force `F_b`, into the existing per-note pressure path
  (+0.25 octave cutoff, +10 % VCA, 6 ms smoothing) [DECISION thresholds;
  REPO path: `ma-constants.md` §9].
- Filter envelope: gate on at key engagement (first contact or a strike),
  re-attack on each strike, release at disengagement. Envelope amount from
  the MIDI-equivalent velocity of §6 [DECISION; open: KB4 by ear].

## 9. Voice lifetime

- Idle when the key is disengaged and `A < 1e-4` (−80 dB). At idle, all `a`
  and `e` snap to literal zero [DECISION, following the ADSR release snap of
  `ma-constants.md` §7].
- Stealing order: the quietest `A` among voices whose key is disengaged,
  otherwise the quietest `A` overall [DECISION].

## 10. Patch section (`.mapatch` version 12)

Per source (VCO1, VCO2, noise, raster, mozaik, Glas grains):

- mode: `off | held | struck | both`;
- contact `1..6` (held and both);
- strike gain `g`.

Per patch: `h`, `r`, `x_L`, `p`, `k`, and the five times of §7.1.

The default contact order is VCO1 K1, VCO2 K2, raster K3, mozaik K4, Glas
grains K5, noise K6 [DECISION; open: KB4 by ear]. A version 11 file loads
with keybed mode off [DECISION].

## 11. Open-items register

| Item | Resolves in |
| --- | --- |
| Felt stiffness and the touchweight of a real key (force against displacement with a scale). Travel is anchored by [GR-SVC]; touchweight by [ERW] | Any time; replaces the §2 decisions |
| Hammer mass graded by register; `R` varying over the travel; rebound 0.4; the 1 mm drop | KB1 traces, KB4 by ear |
| Key mass `m_k0` and the balance against a real grand key | A measured key |
| Bounce window: the organ's 2 ms [REPO] against the measured early bounces of up to 5 ms, and late bounces from the key's rebound at the bottom [MORO20] | KB1 traces, KB4 by ear |
| Black-key travel (about 6 mm on the organ [MORO20]) against one shared `y_ref` | KB1 |
| Velocity-dependent contact offset (faster presses close later [MORO20]), from contact-spring inertia | Not modeled; KB4 by ear decides whether it is needed |
| Key lengths (sources disagree) | A measured keyboard |
| Pulp and muscle constants | KB1 traces, then KB4 by ear |
| Tremor amplitude | KB4 by ear |
| Contact band `h` default and its lower bound | KB4 by ear |
| Damper shape `x_L`, `p` and darkening `k` | KB4 by ear |
| Strike curve and re-strike rule | KB4 by ear |
| All §7.1 times | KB4 by ear |
| Filter-envelope gating | KB4 by ear |
| Layer amplitudes after the ladder or before it | KB4 by ear |
| Default contact order | KB4 by ear |
| Lane version of the layer update | KB2 perf record |
