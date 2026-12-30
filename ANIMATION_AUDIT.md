# Animation and movement audit

Run from the project root with the local installation outside the repository.

```powershell
python tools/audit_animation.py ../extracted_game > build/animation.csv
build/windows/mission_tests.exe ../extracted_game
ctest --test-dir build/windows -R falling_m1020 --output-on-failure
```

The local Fin.pac contains 147 FIN files. The scanner identified 543 candidate
timed labels across those files. It looks for length-prefixed lowercase names
and plausible time intervals. This is an inventory heuristic. A label may
describe a scene node, and other encodings can be missed. The CSV is local.

For each of T0011 through T0016 the scanner checks ten names and the matching
WHOA sound. The asset integration test samples actual mesh positions at ticks
0 and 12 for each of the ten playback modes, checking finite coordinates,
stable vertex counts and nonzero motion.

| FIN label | Current use |
| --- | --- |
| at_rest, fidget_a | Idle and gestures |
| running, lever_pulla | Walking route and interaction |
| falling, falling_flailing | Loss of balance followed by a drop and agent voice |
| hop_a | Jump arc |
| zap | Contact with a laser beam |
| victory | Director close-up |
| landing_good | Decoded and sampled in tests, pending landing transition |

The simulation previously stopped at an arrow when the graph had no successor.
The walker now probes along the outgoing direction, up to 1200 units at
7.5 units per tick. A connected support interval must end before a fall can
start. A torso-height intersection with environment geometry vetoes the drop.
The collision body stays on the last supported step. Only the rendered pose
moves into the gap. The 24-tick balance transition and 32-tick flail are
playback choices. The original falling clip is retimed for this transition.

The M1020 test rotates the last vector through all four orientations, resets
between runs and also exercises the solved layout. Inspect balance.bmp,
fall.bmp and abort.bmp in the test working directory. The three captures
cover the default arrangement. Other orientations are checked numerically.

## Open work

Ladder clips, environment-specific hazards (water, foliage, magma and goo),
specialist gadget tracks, alternative gestures and decorative animation
banks still need event and timing verification. The scanner cannot establish
original event semantics. Camera framing, collision height and timing have
not been verified frame by frame against the original executable.
