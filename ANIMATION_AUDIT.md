# Animation and movement audit

Run from the project root with the local installation outside the repository.

```powershell
python tools/audit_animation.py ../extracted_game > build/animation.csv
build/windows/mission_tests.exe ../extracted_game
ctest --test-dir build/windows -R "falling_m1020|impact_m1010" --output-on-failure
```

The local Fin.pac contains 147 FIN files. The scanner identified 543 candidate
timed labels across those files. It looks for length-prefixed lowercase names
and plausible time intervals. This is an inventory heuristic. A label may
describe a scene node, and other encodings can be missed. The CSV is local.

For each of T0011 through T0016 the scanner checks twenty common names and the matching
WHOA sound. The asset integration test samples actual mesh positions at ticks
0 and 12 for the tested playback modes, checking finite coordinates,
stable vertex counts and nonzero motion.

| FIN label | Current use |
| --- | --- |
| at_rest, fidget_a | Idle and gestures |
| running, lever_pulla | Walking route and interaction |
| falling, falling_flailing | Loss of balance followed by a drop and agent voice |
| hop_a | Jump arc |
| zap | Contact with a laser beam |
| victory | Director close-up |
| landing_good | Eight ticks of recovery after touchdown on a walking route |

The simulation previously stopped at an arrow when the graph had no successor.
The walker now probes along the outgoing direction, up to 1200 units at
7.5 units per tick. A connected support interval must end before a fall can
start. A torso-height intersection with environment geometry vetoes the drop.
The collision body stays on the last supported step. Only the rendered pose
moves into the gap. The 24-tick balance transition and 32-tick flail are
playback choices. The original falling clip is retimed for this transition.

The M1020 test rotates the last vector through all four orientations, resets
between runs and also exercises the solved layout. Inspect balance.bmp,
fall.bmp, immersion.bmp and abort.bmp in the test working directory. The captures
cover the default arrangement. Other orientations are checked numerically.

## Contact and recovery

On the stock M1010 board, the second arrow points at a rail. A torso probe
finds the first wall intersection and reserves 14 units for the agent.
The runner advances from Y = -250 to Y = -340, reacts with landing_bad
and recoils 12 units visually. The clip and clearance are approximations.
The impact_m1010 test captures impact.bmp. A separate assertion checks the
contact position, recoil and reset. This probe covers terminal arrows.
It does not implement continuous wall collision for every graph edge.

OG0040 and OG0042 on a qualifying route split movement into level approach,
vertical traversal and level exit. The reservation and display paths use
the same coordinates. Heights over 76 and up to 180 units are supported
for one ladder between successive contacts. Multiple stacked ladders on a
single edge and exact original timings remain unverified.

Water and foliage use named FIN nodes. The lava lake and goo use material
names. A fall intersects horizontal triangles below the ledge. Immersion
lasts 48 ticks with a particle burst. Voice names come from the FIN clips
and resolve through Audio.pac. The tests launch synthetic walks on E2060
and E3010 geometry and check sinking and disappearance. M1020 enters
foliage and captures immersion.bmp. The automatic shot looks along the gap
from above the ledge. The manual camera stays under player control.

Compound riders use the model's device clip for U0004, U0186, U0057 and
U0201. U0027 uses seated and launch clips. Belts use turbo. The U0022
fuse is tested with the actual M2080 compound and a simulated activation.
The rope action is a provisional interpretation of specialist signals.

## Open work

The resource inventory is broader than playback coverage. In particular,
alternate gestures, decorative tracks, exact sound timing, device-specific
release timing and matching the original game frame by frame remain open.
