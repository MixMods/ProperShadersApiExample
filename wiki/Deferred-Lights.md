# Reading the Deferred Lights

Every light Proper Shaders lights the world with, whoever asked for it: the map's
lamps, vehicles, searchlights, explosions, gun flashes, and the [lights](Lights.md)
made with `PS_LightCreate`. For a mod that draws or detects lights and needs what the
game's own array does not have, such as the cone of a spot light.

**Requires API version 6.** Call everything here from the game thread.

```cpp
PS_Api ps;
if (PS_ApiLoad(&ps) && ps.DeferredLightGet) {
    PS_DeferredLightInfo light;
    PS_DeferredLightInfoInit(&light);         // ALWAYS call this first; once is enough

    const int count = ps.DeferredLightGetCount();
    for (int i = 0; i < count; i++) {
        if (!ps.DeferredLightGet(i, &light)) continue;
        if (light.type == PS_LIGHT_SPOT) {
            // light.position, light.direction, light.spotAngle ...
        }
    }
}
```

## Functions

| Function | |
| --- | --- |
| `int PS_DeferredLightGetCount(void)` | How many lights there are. `0` with the deferred lights off. At most 127. |
| `int PS_DeferredLightGet(int index, PS_DeferredLightInfo* info)` | Fills `info` with one light, from `0` to the count less one, and returns `1`. Returns `0` and zeroes it for any other index. |

The list is gathered once per frame, when the lights of the scene are drawn. If you read
it before that, from a game logic event for example, you get the previous frame's. An
index means nothing in another frame.

## `PS_DeferredLightInfo`

| Field | |
| --- | --- |
| `type` | `PS_LIGHT_POINT` or `PS_LIGHT_SPOT`. |
| `source` | What it comes from, see below. |
| `flags` | `PS_DEFERREDLIGHTFLAG_VISIBLE`: it reaches the camera's view, so it was drawn. `PS_DEFERREDLIGHTFLAG_CAST_SHADOW`: it asks for a shadow; only the nearest that ask get one. |
| `position[3]` | World space. |
| `direction[3]` | The axis of the cone, pointing away from the light, a unit vector. Zero for a point light. |
| `radius` | Where the light has fallen off to nothing. |
| `color[3]` | Linear RGB, 0-1. |
| `intensity` | Multiplies `color`. The user's settings and the map's tweaks are in it already. |
| `spotAngle` | Outer half-angle of the cone, in degrees. `0` for a point light. |
| `entity` | The `CEntity*` it hangs off: the lamp post, the vehicle. Null when there is none or it is not known. Do not keep it for another frame. |
| `handle` | The `PS_LightHandle` of a light made with `PS_LightCreate`, `PS_INVALID_LIGHT` for the others. |

| `source` | |
| --- | --- |
| `PS_DEFERREDLIGHT_GAME` | The map's lamps, fires, and anything else added with `CPointLights::AddLight`, other mods included. |
| `PS_DEFERREDLIGHT_VEHICLE` | Headlights, taillights and the lights of the vehicle's model. |
| `PS_DEFERREDLIGHT_SEARCHLIGHT` | The spot under a searchlight. |
| `PS_DEFERREDLIGHT_EXPLOSION` | Explosions. |
| `PS_DEFERREDLIGHT_MUZZLE_FLASH` | Gun flashes. |
| `PS_DEFERREDLIGHT_API` | Lights made with `PS_LightCreate`. One with `PS_LIGHTFLAG_NO_SURFACE_LIGHTING` is not listed, as it lights nothing. |

Later versions may add sources, so treat one you do not know as any other light.

## The game's own array

`CPointLights::aLights` and `CPointLights::NumLights` keep working for mods that read
them. They hold the lights nearest to the camera, as many as fit: 32, unless a limit
adjuster changed that. The colours and flags are the ones the game asked for, without
Proper Shaders' settings. Explosions, searchlights, API lights and the gun flashes Proper
Shaders replaces are only in the list above.
