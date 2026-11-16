# Shore Waves

The waves that break on the beaches (`[ShoreWaves]` in `ProperShaders - Water.ini`):
change their settings at runtime, and ask what the surf is doing at any point of the
map. Together that is enough for a surfing mod — steer a board on the wave, score a
ride, time a take-off.

**Requires API version 5.** Call everything here from the game thread.

```cpp
PS_Api ps;
if (PS_ApiLoad(&ps) && ps.ShoreWavesGetWaveAt) {
    PS_ShoreWaveInfo wave;
    PS_ShoreWaveInfoInit(&wave);              // ALWAYS call this first

    if (ps.ShoreWavesGetWaveAt(x, y, &wave)) {
        // wave.height, wave.push, wave.timeToCrest ...
    }
}
```

## Functions

| Function | |
| --- | --- |
| `int PS_ShoreWavesIsActive(void)` | `1` while the shore waves run: enabled by the user, with the simulated sea, and a beach near the camera. |
| `int PS_ShoreWavesGetWaveAt(float x, float y, PS_ShoreWaveInfo* info)` | The surf at world `(x, y)`, right now. Returns `1` and fills `info` where there are shore waves; returns `0` and zeroes it anywhere else. |
| `int PS_ShoreWavesSetOption(int option, float value)` | Sets one setting, clamped to its limits. Returns `1`, or `0` for an unknown option. |
| `int PS_ShoreWavesGetOption(int option, float* value)` | Reads the value in use — the ini's, or the one set over it. Returns `1`, or `0` for an unknown option or a null pointer. |
| `void PS_ShoreWavesResetOption(int option)` | Gives one setting back to the ini. `-1` gives them all back. |

## The surf at a point: `PS_ShoreWaveInfo`

Always initialise it with `PS_ShoreWaveInfoInit` — it writes the `structSize` field
that keeps the struct compatible across versions.

`PS_ShoreWavesGetWaveAt` returns `0` on land, out at sea past the surf zone, far from
the camera (the waves exist within about a kilometre of it) and whenever the shore
waves are off. It is cheap enough to call a few dozen times a frame.

**Where the point is**

| Field | |
| --- | --- |
| `weight` | `0..1`, how much of the shore waves there is here. It fades out at the ends of a beach; `0` is none. |
| `distance` | Metres out to sea from the beach's waterline. |
| `along` | Metres along the beach. |
| `toShore[2]` | The way the waves travel, a unit vector `(x, y)`. Its opposite points out to sea. |

**The water**

| Field | |
| --- | --- |
| `height` | Metres the shore waves lift the water here, over the sea's own surface. Negative in a trough. |
| `amplitude` | Half the height, trough to crest, of the wave at this point, in metres. |
| `push[3]` | Metres a second the water carries what is in it, `(x, y, z)`. This is the push Proper Shaders itself applies to swimmers, boats and floating objects. |

**Timing**

| Field | |
| --- | --- |
| `phase` | `0..1` between two crests: at `0` one has just passed, at `1` the next arrives. |
| `timeToCrest` | Seconds until that next crest is here. |
| `crestSpeed` | Metres a second the crests travel at here, along `toShore`. |
| `wave` | The number of the crest that has just passed; the next one is `wave + 1`. The same number for the same wave anywhere on the beach, so a ride can be followed from take-off to the sand. It wraps after 256 waves. |

**The break**

| Field | |
| --- | --- |
| `breaking` | The nearer crest: `0` unbroken, `1` a bore of whitewater. |
| `stage` | The nearer crest's break. Below `0` it is still shoaling; from `0` to `1` its lip is in the air; above `1` it is a bore. |
| `lip` | `0..1`, how much lip is over this point right now. |

### Things to know

- **`height` is the shore waves' share only.** The open sea's own waves are under it.
  For the full water level at a point, ask the game (`CWaterLevel::GetWaterLevel`),
  which Proper Shaders already answers with the drawn sea, shore waves included.
- **The hollow of a plunging face is not in it.** Under a lip the drawn face curves in
  a little more than `height` says.
- **Not every wave has a lip.** Each wave breaks in sections along the beach; only
  those throw one. `PS_SHOREWAVE_BREAK_AMOUNT` sets how much of a crest breaks.

## Settings: `PS_ShoreWaveOption`

The ini keys of the same names, in the same units and limits.

| Option | Limits | |
| --- | --- | --- |
| `PS_SHOREWAVE_PERIOD` | 3 .. 20 | Seconds between waves. |
| `PS_SHOREWAVE_SPEED` | 0.25 .. 4 | How fast the crests travel, over the physical speed. Faster waves also stand further apart. |
| `PS_SHOREWAVE_AMPLITUDE` | 0 .. 2 | Half the swell's height offshore, in metres. Bigger waves break further out. |
| `PS_SHOREWAVE_AMPLITUDE_STORM` | 0 .. 2 | Extra height per unit of the weather's wind. |
| `PS_SHOREWAVE_VARIATION` | 0 .. 1 | How much one wave and one stretch of beach differ from the next. |
| `PS_SHOREWAVE_SURF_SLOPE` | 0.005 .. 0.2 | How gently the sea bed the waves feel rises. Lower is a wider surf zone. |
| `PS_SHOREWAVE_GAMMA` | 0.3 .. 1.5 | A wave breaks when it is this many times the depth. |
| `PS_SHOREWAVE_STEEPNESS` | 0 .. 1 | How sharp the crests are. |
| `PS_SHOREWAVE_BREAK_AMOUNT` | 0 .. 4 | How much of each crest breaks. Higher gives more lips and more whitewater. |
| `PS_SHOREWAVE_BREAK_SPAN` | 0.02 .. 1 | How slowly the lip falls. Higher is a gentler, longer break. |
| `PS_SHOREWAVE_PUSH` | 0 .. 4 | How strongly the waves carry what is in the water. `0` turns the push off. |
| `PS_SHOREWAVE_PUSH_LIP` | 0 .. 4 | The extra shove forwards and down under a falling lip. |

- A value you set **holds over the user's ini**, a settings reload included, until
  you reset it. Reset what you changed when your mod is done with it (the end of a
  minigame, say): `ps.ShoreWavesResetOption(-1)`.
- The settings are **shared by every mod**: the last call wins.
- They take effect from the next frame. Changing the period or the speed moves the
  waves that are already on their way.

## Example: riding a wave

A board that the mod moves itself. The push Proper Shaders applies is switched off
for the ride, so the board is not carried twice, and given back afterwards.

```cpp
void StartRide() {
    ps.ShoreWavesSetOption(PS_SHOREWAVE_PUSH, 0.0f);
    ps.ShoreWavesSetOption(PS_SHOREWAVE_PUSH_LIP, 0.0f);
}

void EndRide() {
    ps.ShoreWavesResetOption(PS_SHOREWAVE_PUSH);
    ps.ShoreWavesResetOption(PS_SHOREWAVE_PUSH_LIP);
}

// Every frame of the ride.
void UpdateRide(float boardX, float boardY) {
    PS_ShoreWaveInfo wave;
    PS_ShoreWaveInfoInit(&wave);
    if (!ps.ShoreWavesGetWaveAt(boardX, boardY, &wave)) {
        EndRide();                      // off the wave: out of the surf zone
        return;
    }

    // On the face of the incoming wave: the last part of the phase, before the crest.
    bool onFace = wave.phase > 0.8f;

    // The wave carries the board at its own pace, towards the beach.
    float vx = wave.toShore[0] * wave.crestSpeed;
    float vy = wave.toShore[1] * wave.crestSpeed;

    // Score: a bigger wave, and riding just ahead of the breaking part of it.
    float score = wave.amplitude * 2.0f * (onFace ? 1.0f : 0.25f);
    if (wave.lip > 0.5f) {
        score *= 3.0f;                  // under the lip: in the barrel
    }
    if (wave.breaking > 0.9f && !onFace) {
        // Caught by the whitewater.
    }
}
```

To follow one wave, remember `wave.wave + 1` at take-off (the crest that is coming)
and compare it each frame: once `wave.wave` has reached it, that crest has passed the
board.
