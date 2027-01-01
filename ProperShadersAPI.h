//=============================================================================
// ProperShadersAPI.h - public API of ProperShaders.asi
//
// This header is DEPENDENCY-FREE and C-compatible on purpose: copy it into
// your own .asi/.dll project and you are done. Nothing here is linked - every
// entry point is resolved at runtime with GetProcAddress() from the already
// loaded "ProperShaders.asi" module, so your mod keeps working (with the
// effects simply absent) when ProperShaders is not installed.
//
// Minimal use:
//
//     #include "ProperShadersAPI.h"
//
//     PS_Api ps;
//     PS_ApiLoad(&ps);                       // 0 if not installed
//
//     PS_LightDesc d;
//     PS_LightDescInit(&d);                  // ALWAYS call this first
//     d.type        = PS_LIGHT_POINT;
//     d.position[0] = x; d.position[1] = y; d.position[2] = z;
//     d.radius      = 12.0f;
//     d.color[0]    = 1.0f; d.color[1] = 0.6f; d.color[2] = 0.2f;
//     d.intensity   = 2.0f;
//     d.fogMode     = PS_FOGMODE_NORMAL;     // let it glow in volumetric fog
//
//     PS_LightHandle h = ps.LightCreate(&d);
//     ...
//     ps.LightSetPosition(h, x, y, z);       // cheap, call it every frame
//     ...
//     ps.LightDestroy(h);
//
// ABI stability
//   PS_LightDesc is versioned by its own structSize field, which
//   PS_LightDescInit() fills in. Future ProperShaders versions may APPEND
//   fields to it; they will keep reading older, smaller structs correctly, so
//   a mod built against this header does not need recompiling. Never reorder
//   or resize existing fields, and never set structSize by hand.
//=============================================================================

#ifndef PROPERSHADERS_API_H
#define PROPERSHADERS_API_H

#ifdef __cplusplus
extern "C" {
#endif

//-----------------------------------------------------------------------------
// Versioning
//-----------------------------------------------------------------------------

// Bumped only when the API gains something. Compare against PS_GetApiVersion()
// to find out what the INSTALLED ProperShaders supports; a runtime version
// lower than the one you built against means the newer entry points are
// missing and PS_ApiLoad() will have left them null.
#define PS_API_VERSION 8

// History:
//   1  lights (PS_LightCreate ...)
//   2  state queries (PS_GetVersion, PS_IsUsing*, buffers ...)
//   3  PS_LIGHTFLAG_CAST_SHADOW
//   4  PS_SetVehicleLightsEnabled / PS_GetVehicleLightsEnabled
//   5  shore waves (PS_ShoreWaves*)
//   6  reading every deferred light (PS_DeferredLight*)
//   7  the global reflections (PS_GetReflectionCubemap, PS_GetReflectionPanorama)
//   8  PS_IsUsingDX12

//-----------------------------------------------------------------------------
// Types
//-----------------------------------------------------------------------------

// Opaque light identifier. 0 is never a valid light, so it doubles as "none".
// Handles are not reused: destroying a light permanently invalidates its
// handle, and calling any function with a stale one fails cleanly rather than
// touching whatever light took over the slot.
typedef unsigned int PS_LightHandle;

#define PS_INVALID_LIGHT ((PS_LightHandle)0)

// A Direct3D 9 texture, as returned by the render target getters. Declared
// rather than included so this header still pulls in nothing: include d3d9.h
// yourself, in either order, to do anything with the pointer.
#ifdef __cplusplus
struct IDirect3DTexture9;
typedef IDirect3DTexture9* PS_Texture;
struct IDirect3DCubeTexture9;
typedef IDirect3DCubeTexture9* PS_CubeTexture;
#else
typedef void* PS_Texture;
typedef void* PS_CubeTexture;
#endif

// PS_LightDesc::type
enum PS_LightType
{
    // Omnidirectional. direction[] is ignored.
    PS_LIGHT_POINT = 0,

    // Cone along direction[], with spotAngle as its outer half-angle.
    PS_LIGHT_SPOT  = 1
};

// PS_LightDesc::fogMode - whether the light lights up the volumetric fog
// MEDIUM around it, i.e. the soft glowing ball a street lamp gets on a foggy
// night. Independent from beamMode: this is the omnidirectional in-scattering,
// that one is the visible cone.
enum PS_FogMode
{
    // Lights surfaces only. Cheapest, and correct for lights that should not
    // read as a physical source (a fill light, a gameplay highlight).
    PS_FOGMODE_NONE   = 0,

    // Scatters in the fog. Costs one slot of a small per-frame budget, handed
    // out closest-and-brightest first, so a light far from the camera may not
    // get one. Requires the user to have volumetric fog enabled.
    PS_FOGMODE_NORMAL = 1
};

// PS_LightDesc::beamMode - the visible volumetric cone of a spot light (the
// shaft of a headlamp in the rain). Point lights have no cone, so AUTO leaves
// them alone.
enum PS_BeamMode
{
    PS_BEAMMODE_NONE   = 0,     // never draw a beam
    PS_BEAMMODE_AUTO   = 1,     // beam for spot lights, nothing for point lights
    PS_BEAMMODE_ALWAYS = 2      // beam even for a point light, along direction[]
};

// PS_LightDesc::flags - bit field.
enum PS_LightFlags
{
    PS_LIGHTFLAG_NONE = 0,

    // Keep the light registered but stop rendering it. Cheaper than
    // destroy/create for something that blinks or is toggled by the player.
    PS_LIGHTFLAG_DISABLED = 1u << 0,

    // Skip the deferred surface pass: the light stops illuminating geometry
    // but still feeds fog and beams. For a light meant to be seen as a glow in
    // the air rather than as something lighting the street.
    PS_LIGHTFLAG_NO_SURFACE_LIGHTING = 1u << 1,

    // Ignore the per-area light tweaks the map config applies (those dim or
    // brighten lights in specific parts of the map). Set it for lights that
    // must keep exactly the intensity you asked for - a scripted cutscene
    // light, a flashlight the player carries.
    PS_LIGHTFLAG_IGNORE_AREA_TWEAKS = 1u << 2,

    // Ask for a real shadow: what stands in the light blocks it. The nearest
    // lights that ask get one, as many as the user gave room for, and a point
    // light takes six times the room of a spot light, so ask only for lights
    // that need it. Ignored unless the user has local shadows enabled.
    // Requires API version 3.
    PS_LIGHTFLAG_CAST_SHADOW = 1u << 3
};

// The light description. Always initialise with PS_LightDescInit() - it is the
// only thing that sets structSize, and it fills in defaults that render as a
// plausible white lamp, so you only assign what you actually care about.
typedef struct PS_LightDesc
{
    // Set by PS_LightDescInit(). Do not touch.
    unsigned int structSize;

    int          type;              // PS_LightType
    unsigned int flags;             // PS_LightFlags

    // GTA world space, in game units (roughly metres).
    float        position[3];

    // Spot direction, pointing AWAY from the light. Normalised internally, so
    // any non-zero length is fine. Ignored for point lights.
    float        direction[3];

    // Distance at which the light has fallen off to nothing. This is the
    // whole extent of the light, not a "useful" range: cost grows with the
    // screen area it covers, so prefer a small radius with a higher intensity
    // over a huge dim sphere.
    float        radius;

    // Linear RGB, each clamped to 0..1. To go brighter than white, raise
    // intensity rather than pushing colour components past 1.
    float        color[3];

    // Multiplier on top of the global light intensity the user configured.
    // 1.0 is "as bright as a normal game light of this radius".
    float        intensity;

    // Outer half-angle of the cone, in degrees, 1..89. The soft edge of the
    // cone is added inside this angle. Spot lights only.
    float        spotAngle;

    int          fogMode;           // PS_FogMode
    float        fogIntensity;      // multiplier for the fog glow alone

    int          beamMode;          // PS_BeamMode
    float        beamLength;        // 0 = use the configured default
    float        beamIntensity;     // multiplier for the beam alone

    // Self-destruct timer, in gameplay milliseconds (it does not run while the
    // game is paused). 0 = the light lives until you destroy it. Use it for
    // one-shot lights - a muzzle flash, a spark, an explosion - so a missed
    // cleanup path cannot leak a light that stays lit forever.
    unsigned int lifetimeMs;

    // Tail of lifetimeMs spent fading to black, so a timed light goes out
    // smoothly instead of popping. Clamped to lifetimeMs. Ignored when
    // lifetimeMs is 0.
    unsigned int fadeOutMs;
} PS_LightDesc;

//-----------------------------------------------------------------------------
// Entry points
//
// The signatures below are what ProperShaders.asi exports, by these exact
// names, as undecorated __cdecl. Use PS_Api / PS_ApiLoad() rather than
// declaring them yourself.
//-----------------------------------------------------------------------------

// Returns PS_API_VERSION of the INSTALLED build. Always present, and always
// the first thing to call.
typedef int (__cdecl *PS_GetApiVersion_t)(void);

// Registers a light and returns its handle, or PS_INVALID_LIGHT if desc is
// invalid or the registry is full (see PS_LightGetCapacity).
typedef PS_LightHandle (__cdecl *PS_LightCreate_t)(const PS_LightDesc* desc);

// Replaces every property of an existing light, lifetime included: the
// countdown restarts. Returns 1 on success, 0 for a stale handle or an invalid
// desc. For the common per-frame case, prefer the setters below.
typedef int (__cdecl *PS_LightUpdate_t)(PS_LightHandle light, const PS_LightDesc* desc);

// Fills desc with the current properties of the light. Call PS_LightDescInit()
// on desc first: structSize tells ProperShaders how much of it to write, so
// the call stays correct against a newer build with a bigger struct.
typedef int (__cdecl *PS_LightGet_t)(PS_LightHandle light, PS_LightDesc* desc);

// Cheap single-property setters, safe to call every frame. Each returns 1 on
// success, 0 for a stale handle.
typedef int (__cdecl *PS_LightSetPosition_t)(PS_LightHandle light, float x, float y, float z);
typedef int (__cdecl *PS_LightSetDirection_t)(PS_LightHandle light, float x, float y, float z);
typedef int (__cdecl *PS_LightSetColor_t)(PS_LightHandle light, float r, float g, float b, float intensity);
typedef int (__cdecl *PS_LightSetRadius_t)(PS_LightHandle light, float radius);
typedef int (__cdecl *PS_LightSetEnabled_t)(PS_LightHandle light, int enabled);

// Unregisters the light. Returns 1 if it existed. Destroying an already
// destroyed or never valid handle is harmless and returns 0.
typedef int (__cdecl *PS_LightDestroy_t)(PS_LightHandle light);

// 1 while the handle refers to a live light.
typedef int (__cdecl *PS_LightExists_t)(PS_LightHandle light);

// Diagnostics: how many API lights are registered right now, and how many the
// registry can hold in total (shared by every mod on the system).
typedef int (__cdecl *PS_LightGetCount_t)(void);
typedef int (__cdecl *PS_LightGetCapacity_t)(void);

// Switches off (0) or back on (1) every light Proper Shaders adds for
// vehicles: headlights, taillights, brake lights and the lights in the vehicle
// models' 2dfx, together with their volumetric beams and local shadows. For a
// mod that draws vehicle lights its own way - it can recreate them with
// PS_LightCreate. The game's own coronas and light sprites are not affected.
//
// On by default. A single switch shared by every mod, not a counter: the last
// call wins. Takes effect from the next frame and survives a settings reload.
// Call it from the game thread. Requires API version 4.
typedef void (__cdecl *PS_SetVehicleLightsEnabled_t)(int enabled);
typedef int  (__cdecl *PS_GetVehicleLightsEnabled_t)(void);

//-----------------------------------------------------------------------------
// Reading the deferred lights (API version 6 and up)
//
// Every light Proper Shaders lights the world with, whoever asked for it: the
// map's lamps, vehicles, searchlights, explosions, gun flashes and the lights
// of PS_LightCreate. For a mod that draws or detects lights and wants more than
// the game's own array has - which spot lights are, their cones, their final
// brightness, what they hang off.
//
//     PS_DeferredLightInfo light;
//     int i, count = ps.DeferredLightGetCount();
//     PS_DeferredLightInfoInit(&light);          // once is enough
//     for (i = 0; i < count; ++i)
//         if (ps.DeferredLightGet(i, &light)) { ... }
//
// The list is gathered once per frame, when the scene's lights are drawn. Read
// before that, it is the previous frame's. An index means nothing in another
// frame. Call it from the game thread.
//
// The game's own array (CPointLights::aLights and NumLights) stays filled too,
// with the nearest lights that fit in it, 32 unless a limit adjuster changed it.
//-----------------------------------------------------------------------------

// PS_DeferredLightInfo::source. Later versions may add to these.
enum PS_DeferredLightSource
{
    PS_DEFERREDLIGHT_GAME         = 0,  // the map's lamps, fires and whatever else goes through CPointLights::AddLight
    PS_DEFERREDLIGHT_VEHICLE      = 1,  // headlights, taillights and the lights of the vehicle's model
    PS_DEFERREDLIGHT_SEARCHLIGHT  = 2,  // the spot under a searchlight
    PS_DEFERREDLIGHT_EXPLOSION    = 3,
    PS_DEFERREDLIGHT_MUZZLE_FLASH = 4,
    PS_DEFERREDLIGHT_API          = 5,  // PS_LightCreate; see handle
    PS_DEFERREDLIGHT_EXTRA        = 6   // a lamp of an "ExtraLights" section of a .psjson
};

// PS_DeferredLightInfo::flags - bit field.
enum PS_DeferredLightFlags
{
    // It reaches the camera's view, so it was drawn. The others were left out.
    PS_DEFERREDLIGHTFLAG_VISIBLE     = 1u << 0,

    // It asks for a shadow. Only the nearest that ask get one.
    PS_DEFERREDLIGHTFLAG_CAST_SHADOW = 1u << 1
};

// One light. Versioned by structSize, as PS_LightDesc is: call
// PS_DeferredLightInfoInit() first; later versions only append fields.
typedef struct PS_DeferredLightInfo
{
    unsigned int structSize;
    int          type;          // PS_LightType
    int          source;        // PS_DeferredLightSource
    unsigned int flags;         // PS_DeferredLightFlags
    float        position[3];   // GTA world space
    float        direction[3];  // the cone's axis, pointing away from the light, a unit vector; zero for a point light
    float        radius;        // where the light has fallen off to nothing
    float        color[3];      // linear RGB, 0..1
    float        intensity;     // multiplies color: the user's settings and the map's tweaks are in it already
    float        spotAngle;     // outer half-angle of the cone, in degrees; 0 for a point light
    void*        entity;        // the CEntity it hangs off, or null when there is none or it is not known.
                                // Good for this frame only: the game may delete the entity later
    PS_LightHandle handle;      // for PS_DEFERREDLIGHT_API; PS_INVALID_LIGHT for the others
} PS_DeferredLightInfo;

static __inline void PS_DeferredLightInfoInit(PS_DeferredLightInfo* info)
{
    unsigned char* p = (unsigned char*)info;
    unsigned int   i;
    for (i = 0; i < (unsigned int)sizeof(PS_DeferredLightInfo); ++i) p[i] = 0;
    info->structSize = (unsigned int)sizeof(PS_DeferredLightInfo);
}

// How many there are; 0 with the deferred lights off.
typedef int (__cdecl *PS_DeferredLightGetCount_t)(void);

// Fills info with light number index, from 0 to the count less one. Returns 1,
// or 0 for any other index, and zeroes info then (structSize kept).
typedef int (__cdecl *PS_DeferredLightGet_t)(int index, PS_DeferredLightInfo* info);

//-----------------------------------------------------------------------------
// State queries
//
// Read-only, and cheap enough to poll every frame - each one is a single read
// of a value the renderer already maintains. That also means they only mean
// anything on the game thread, while a frame is being built.
//
// Deliberately flat: one function per fact, no structs and no enums, so you
// resolve the handful you need and a missing one costs you nothing but a null
// pointer. All booleans are int: 1 for true, 0 for false.
//-----------------------------------------------------------------------------

// ---- Version and lifecycle ----

// The version of Proper Shaders itself, as major*10000 + minor*100 + patch,
// so 1.2.3 reads as 10203. Compare with <. Unrelated to PS_GetApiVersion(),
// which versions the API rather than the mod.
typedef int (__cdecl *PS_GetVersion_t)(void);

// 1 once Proper Shaders has finished its first-frame initialisation. Until
// then the render state and the buffers below are not meaningful yet.
typedef int (__cdecl *PS_IsInitialized_t)(void);

// Re-reads the ini files, the same thing the PSRLD cheat does: every feature is
// taken down and built again from the files, at the top of the next frame. It
// costs a hitch and restarts the temporal effects' histories, so it is for
// tuning, not for calling every frame.
typedef void (__cdecl *PS_ReloadSettings_t)(void);

// ---- Which features the user has enabled ----
//
// These reflect the user's configuration, so they are fixed for the run (until
// a settings reload) and are what to branch on when deciding whether an effect
// of your own is worth doing at all.

typedef int (__cdecl *PS_IsUsingDeferredRenderer_t)(void);
typedef int (__cdecl *PS_IsUsingDeferredLights_t)(void);
typedef int (__cdecl *PS_IsUsingGlobalReflections_t)(void);
typedef int (__cdecl *PS_IsUsingHDR_t)(void);
typedef int (__cdecl *PS_IsUsingReversedDepthBuffer_t)(void);

// Returns 1 while the DirectX 12 renderer draws the game, 0 with DirectX 9 or
// with the mod disabled (API version 8 and up). It is what really runs: 0 too
// when DirectX 12 was chosen in the ini but could not start.
//
// Decided while ProperShaders.asi loads, and it never changes after that. With
// DirectX 12 the textures and buffers of the game live in the renderer's own
// 64-bit process, and custom shaders of other mods do not run.
typedef int (__cdecl *PS_IsUsingDX12_t)(void);

// Directional (sun/moon) shadows specifically.
typedef int (__cdecl *PS_IsUsingGlobalShadows_t)(void);

// True if ANY shadow system is on: global shadows, skylight, or local shadows.
typedef int (__cdecl *PS_IsUsingAnyShadows_t)(void);

// Which pipeline replaced the game's own, per object class. 0 always means the
// stock unlit PC pipeline, i.e. Proper Shaders is not shading that class:
//   World:    0 = PC unlit, 1 = PS2 PBR
//   Vehicles: 0 = PC unlit, 1 = PS2 lit, 2 = Modern PBR
//   Skins:    0 = PC unlit, 1 = PC lit
typedef int (__cdecl *PS_GetWorldPipeline_t)(void);
typedef int (__cdecl *PS_GetVehiclePipeline_t)(void);
typedef int (__cdecl *PS_GetSkinPipeline_t)(void);

// ---- What is rendering right now ----
//
// These change many times per frame. Read them from inside a render hook, not
// from game logic.

typedef int (__cdecl *PS_IsDeferredPass_t)(void);
typedef int (__cdecl *PS_IsForwardPass_t)(void);

// 1 only for the one render call per frame that is the real scene pass.
//
// Proper Shaders renders the world several times a frame - shadow maps,
// reflection captures, and so on - and a render hook of yours fires for every
// one of them. Gating on this is how you run per-frame work exactly once, in
// the pass the player actually sees.
typedef int (__cdecl *PS_IsMostCommonRenderCall_t)(void);

typedef int (__cdecl *PS_IsRenderingScene_t)(void);
typedef int (__cdecl *PS_IsRenderingPostFX_t)(void);

// The re-render passes, each 1 only while that capture is being built.
typedef int (__cdecl *PS_IsCapturingGlobalShadows_t)(void);   // sun/moon shadow map
typedef int (__cdecl *PS_IsCapturingLocalShadows_t)(void);    // local shadow atlas
typedef int (__cdecl *PS_IsCapturingSkylight_t)(void);
typedef int (__cdecl *PS_IsCapturingReflections_t)(void);

typedef int (__cdecl *PS_IsCapturingDepth_t)(void);
typedef int (__cdecl *PS_IsDepthCapturedThisFrame_t)(void);

// ---- Lighting ----

// How much the directional shadows are actually shaping the scene this frame,
// 0..1. Zero whenever they cannot contribute at all - switched off, suppressed
// for the frame, or indoors - and otherwise the night fade scaled by the
// current sun strength.
//
// A different question from PS_IsUsingGlobalShadows(): that says the feature
// is on, this says whether it is doing anything at this moment.
typedef float (__cdecl *PS_GetGlobalShadowsInfluence_t)(void);

// ---- Render targets ----
//
// Every one of these is a BORROWED pointer, valid only for the call that asked
// for it:
//   * Re-fetch it every time. They are recreated on a device reset and on any
//     resolution change.
//   * Always null check. A buffer is null when the feature that owns it is off
//     or has not run yet this frame.
//   * Never Release() one, and never AddRef(). You do not own it.
// Reading one outside a render hook is meaningless; writing to one is not
// supported.

typedef PS_Texture (__cdecl *PS_GetDepthBuffer_t)(void);
typedef PS_Texture (__cdecl *PS_GetNormalsLayerBuffer_t)(void);
typedef PS_Texture (__cdecl *PS_GetMotionVectorBuffer_t)(void);
typedef PS_Texture (__cdecl *PS_GetShadowsMask_t)(void);

// The deferred G-buffer. All null unless the deferred renderer is on.
typedef PS_Texture (__cdecl *PS_GetDeferredAlbedoBuffer_t)(void);
typedef PS_Texture (__cdecl *PS_GetDeferredMaterialsBuffer_t)(void);
typedef PS_Texture (__cdecl *PS_GetDeferredEmissiveBuffer_t)(void);
typedef PS_Texture (__cdecl *PS_GetDeferredLightingBuffer_t)(void);
typedef PS_Texture (__cdecl *PS_GetDeferredLightsBuffer_t)(void);

// The global reflections capture: a cube map of the world around the camera
// (API version 7 and up). The same borrowed pointer rules as above, and always
// a finished capture: all six faces, with every mip level.
//
// Look it up with a WORLD space direction, z up, exactly as it is: no axis
// swap. The colors are as displayed (gamma, 0..1). Higher mip levels stand in
// for rougher surfaces. Read the size and format with GetLevelDesc().
//
// Two captures take turns, so the pointer changes even without a reset.
//
// Null when global reflections are off, before the first capture is finished,
// and always with the DirectX 12 renderer: there the cube lives in the
// renderer's own 64-bit process and no Direct3D 9 texture of it exists. Use the
// panorama below to support both renderers.
typedef PS_CubeTexture (__cdecl *PS_GetReflectionCubemap_t)(void);

// The same capture unwrapped to one 512x256 2D texture, with BOTH renderers
// (API version 7 and up). The borrowed pointer rules above apply.
//
// For a WORLD space direction (x, y, z) of length 1, z up:
//     u = atan2(y, x) / (2 * pi) + 0.5
//     v = acos(z) / pi
//
// It is only kept up to date while it is asked for, so call this every frame
// you use it. The first calls return null until it has been drawn; it stops
// updating half a second after the last call. Also null when global
// reflections are off.
//
// Draw with it like with any other texture of the game. With the DirectX 12
// renderer it has a single mip level, cannot be locked, and custom pixel
// shaders of other mods do not run there.
typedef PS_Texture (__cdecl *PS_GetReflectionPanorama_t)(void);

//-----------------------------------------------------------------------------
// Shore waves (API version 5 and up)
//
// The waves that break on the beaches ([ShoreWaves] in ProperShaders -
// Water.ini): their settings, and what the surf is doing at any point - enough
// for a surfing mod to steer a board, score a ride or time a wave. Call all of
// it from the game thread.
//-----------------------------------------------------------------------------

// The settings PS_ShoreWavesSetOption / GetOption take: the ini keys of the
// same names, in the same units and limits.
enum PS_ShoreWaveOption
{
    PS_SHOREWAVE_PERIOD          = 0,   // seconds between waves, 3..20
    PS_SHOREWAVE_SPEED           = 1,   // the crests' pace over the physical one, 0.25..4
    PS_SHOREWAVE_AMPLITUDE       = 2,   // half the swell's height offshore, metres, 0..2
    PS_SHOREWAVE_AMPLITUDE_STORM = 3,   // extra per unit of the weather's wind, 0..2
    PS_SHOREWAVE_VARIATION       = 4,   // 0..1
    PS_SHOREWAVE_SURF_SLOPE      = 5,   // 0.005..0.2
    PS_SHOREWAVE_GAMMA           = 6,   // 0.3..1.5
    PS_SHOREWAVE_STEEPNESS       = 7,   // 0..1
    PS_SHOREWAVE_BREAK_AMOUNT    = 8,   // 0..4
    PS_SHOREWAVE_BREAK_SPAN      = 9,   // 0.02..1
    PS_SHOREWAVE_PUSH            = 10,  // how strongly the waves carry what is in the water, 0..4; 0 is off
    PS_SHOREWAVE_PUSH_LIP        = 11   // the extra shove under a falling lip, 0..4
};

// The surf at one point, right now. Versioned by structSize, as PS_LightDesc
// is: call PS_ShoreWaveInfoInit() first; later versions only append fields.
typedef struct PS_ShoreWaveInfo
{
    unsigned int structSize;
    float weight;        // 0..1, how much of the shore waves there is here; 0 is none
    float distance;      // metres out to sea from the beach's line
    float along;         // metres along the beach
    float toShore[2];    // the way the waves travel, a unit vector (x, y)
    float height;        // metres the shore waves lift the water here, over the sea's own surface
    float amplitude;     // half the height, trough to crest, of the wave at this point, metres
    float phase;         // 0..1 between two crests: 0 one has just passed, 1 the next arrives
    float timeToCrest;   // seconds until that next crest is here
    float crestSpeed;    // metres a second the crests travel at here, along toShore
    float breaking;      // the nearer crest: 0 unbroken .. 1 a bore
    float stage;         // the nearer crest's break: < 0 shoaling, 0..1 its lip in the air, > 1 a bore
    float lip;           // 0..1, how much lip is over this point right now
    float push[3];       // metres a second the water carries what is in it (x, y, z): the push
                         // Proper Shaders itself applies to swimmers, boats and objects
    int   wave;          // the number of the crest that has just passed; the next is wave + 1.
                         // The same number for the same wave anywhere on the beach - until it
                         // wraps, after 256 waves.
} PS_ShoreWaveInfo;

static __inline void PS_ShoreWaveInfoInit(PS_ShoreWaveInfo* info)
{
    unsigned char* p = (unsigned char*)info;
    unsigned int   i;
    for (i = 0; i < (unsigned int)sizeof(PS_ShoreWaveInfo); ++i) p[i] = 0;
    info->structSize = (unsigned int)sizeof(PS_ShoreWaveInfo);
}

// Sets one setting, clamped to its limits. It holds over the ini - a settings
// reload included - until PS_ShoreWavesResetOption. Returns 1, or 0 for an
// unknown option. Takes effect from the next frame; changing the period or
// the speed moves the waves that are already on their way.
typedef int (__cdecl *PS_ShoreWavesSetOption_t)(int option, float value);

// Reads the value in use - the ini's, or the one set over it. Returns 1, or 0
// for an unknown option or a null pointer.
typedef int (__cdecl *PS_ShoreWavesGetOption_t)(int option, float* value);

// Gives one setting back to the ini; -1 gives them all back.
typedef void (__cdecl *PS_ShoreWavesResetOption_t)(int option);

// 1 while the shore waves run: enabled, with the simulated sea, and a beach
// near the camera.
typedef int (__cdecl *PS_ShoreWavesIsActive_t)(void);

// The surf at world (x, y). Returns 1 and fills info where there are shore
// waves; returns 0 and zeroes it (structSize kept) anywhere else - on land,
// out at sea, far from the camera (the waves exist within about a kilometre of
// it) or with the shore waves off. Cheap enough to call a few dozen times a
// frame.
typedef int (__cdecl *PS_ShoreWavesGetWaveAt_t)(float x, float y, PS_ShoreWaveInfo* info);

//-----------------------------------------------------------------------------
// Loader
//-----------------------------------------------------------------------------

// Every entry point in one struct. A member is null when the installed
// ProperShaders is older than the version that introduced it, so a mod
// supporting several versions can test the pointer instead of the version
// number.
typedef struct PS_Api
{
    // 0 when ProperShaders is not installed.
    int                     version;

    PS_GetApiVersion_t      GetApiVersion;

    PS_LightCreate_t        LightCreate;
    PS_LightUpdate_t        LightUpdate;
    PS_LightGet_t           LightGet;
    PS_LightSetPosition_t   LightSetPosition;
    PS_LightSetDirection_t  LightSetDirection;
    PS_LightSetColor_t      LightSetColor;
    PS_LightSetRadius_t     LightSetRadius;
    PS_LightSetEnabled_t    LightSetEnabled;
    PS_LightDestroy_t       LightDestroy;
    PS_LightExists_t        LightExists;
    PS_LightGetCount_t      LightGetCount;
    PS_LightGetCapacity_t   LightGetCapacity;

    // Vehicle lights switch (API version 4 and up)
    PS_SetVehicleLightsEnabled_t SetVehicleLightsEnabled;
    PS_GetVehicleLightsEnabled_t GetVehicleLightsEnabled;

    // Reading the deferred lights (API version 6 and up)
    PS_DeferredLightGetCount_t      DeferredLightGetCount;
    PS_DeferredLightGet_t           DeferredLightGet;

    // Shore waves (API version 5 and up)
    PS_ShoreWavesSetOption_t        ShoreWavesSetOption;
    PS_ShoreWavesGetOption_t        ShoreWavesGetOption;
    PS_ShoreWavesResetOption_t      ShoreWavesResetOption;
    PS_ShoreWavesIsActive_t         ShoreWavesIsActive;
    PS_ShoreWavesGetWaveAt_t        ShoreWavesGetWaveAt;

    // State queries (API version 2 and up)
    PS_GetVersion_t                 GetVersion;
    PS_IsInitialized_t              IsInitialized;
    PS_ReloadSettings_t             ReloadSettings;

    PS_IsUsingDeferredRenderer_t    IsUsingDeferredRenderer;
    PS_IsUsingDeferredLights_t      IsUsingDeferredLights;
    PS_IsUsingGlobalReflections_t   IsUsingGlobalReflections;
    PS_IsUsingHDR_t                 IsUsingHDR;
    PS_IsUsingReversedDepthBuffer_t IsUsingReversedDepthBuffer;
    PS_IsUsingGlobalShadows_t       IsUsingGlobalShadows;
    PS_IsUsingAnyShadows_t          IsUsingAnyShadows;
    PS_GetWorldPipeline_t           GetWorldPipeline;
    PS_GetVehiclePipeline_t         GetVehiclePipeline;
    PS_GetSkinPipeline_t            GetSkinPipeline;

    PS_IsDeferredPass_t             IsDeferredPass;
    PS_IsForwardPass_t              IsForwardPass;
    PS_IsMostCommonRenderCall_t     IsMostCommonRenderCall;
    PS_IsRenderingScene_t           IsRenderingScene;
    PS_IsRenderingPostFX_t          IsRenderingPostFX;
    PS_IsCapturingGlobalShadows_t   IsCapturingGlobalShadows;
    PS_IsCapturingLocalShadows_t    IsCapturingLocalShadows;
    PS_IsCapturingSkylight_t        IsCapturingSkylight;
    PS_IsCapturingReflections_t     IsCapturingReflections;
    PS_IsCapturingDepth_t           IsCapturingDepth;
    PS_IsDepthCapturedThisFrame_t   IsDepthCapturedThisFrame;

    PS_GetGlobalShadowsInfluence_t  GetGlobalShadowsInfluence;

    PS_GetDepthBuffer_t             GetDepthBuffer;
    PS_GetNormalsLayerBuffer_t      GetNormalsLayerBuffer;
    PS_GetMotionVectorBuffer_t      GetMotionVectorBuffer;
    PS_GetShadowsMask_t             GetShadowsMask;
    PS_GetDeferredAlbedoBuffer_t    GetDeferredAlbedoBuffer;
    PS_GetDeferredMaterialsBuffer_t GetDeferredMaterialsBuffer;
    PS_GetDeferredEmissiveBuffer_t  GetDeferredEmissiveBuffer;
    PS_GetDeferredLightingBuffer_t  GetDeferredLightingBuffer;
    PS_GetDeferredLightsBuffer_t    GetDeferredLightsBuffer;

    // Global reflections (API version 7 and up)
    PS_GetReflectionCubemap_t       GetReflectionCubemap;
    PS_GetReflectionPanorama_t      GetReflectionPanorama;

    // The renderer in use (API version 8 and up)
    PS_IsUsingDX12_t                IsUsingDX12;
} PS_Api;

// Fills desc with defaults: a white omnidirectional lamp, 10 units across,
// lighting surfaces only.
static __inline void PS_LightDescInit(PS_LightDesc* desc)
{
    unsigned char* p = (unsigned char*)desc;
    unsigned int   i;
    for (i = 0; i < (unsigned int)sizeof(PS_LightDesc); ++i) p[i] = 0;

    desc->structSize    = (unsigned int)sizeof(PS_LightDesc);
    desc->type          = PS_LIGHT_POINT;
    desc->flags         = PS_LIGHTFLAG_NONE;
    desc->radius        = 10.0f;
    desc->color[0]      = 1.0f;
    desc->color[1]      = 1.0f;
    desc->color[2]      = 1.0f;
    desc->intensity     = 1.0f;
    desc->direction[2]  = -1.0f;    // straight down, the useful default for a spot
    desc->spotAngle     = 45.0f;
    desc->fogMode       = PS_FOGMODE_NONE;
    desc->fogIntensity  = 1.0f;
    desc->beamMode      = PS_BEAMMODE_NONE;
    desc->beamLength    = 0.0f;
    desc->beamIntensity = 1.0f;
    desc->lifetimeMs    = 0;
    desc->fadeOutMs     = 0;
}

#if defined(_WIN32) || defined(_WIN64)

// Resolves every entry point from an already loaded ProperShaders.asi.
// Returns 1 when ProperShaders is present, 0 when it is not - in which case
// api is zeroed, so `if (api.LightCreate)` is a valid guard everywhere.
//
// Call it AFTER ProperShaders has loaded. From a plugin-sdk mod that means an
// initialisation event rather than DllMain, which runs while the loader is
// still bringing the other .asi files up.
static __inline int PS_ApiLoad(PS_Api* api)
{
    HMODULE module;
    unsigned char* p = (unsigned char*)api;
    unsigned int   i;
    for (i = 0; i < (unsigned int)sizeof(PS_Api); ++i) p[i] = 0;

    module = GetModuleHandleA("ProperShaders.asi");
    if (!module) return 0;

    api->GetApiVersion = (PS_GetApiVersion_t)GetProcAddress(module, "PS_GetApiVersion");
    if (!api->GetApiVersion) return 0;

    api->version = api->GetApiVersion();

    api->LightCreate       = (PS_LightCreate_t)      GetProcAddress(module, "PS_LightCreate");
    api->LightUpdate       = (PS_LightUpdate_t)      GetProcAddress(module, "PS_LightUpdate");
    api->LightGet          = (PS_LightGet_t)         GetProcAddress(module, "PS_LightGet");
    api->LightSetPosition  = (PS_LightSetPosition_t) GetProcAddress(module, "PS_LightSetPosition");
    api->LightSetDirection = (PS_LightSetDirection_t)GetProcAddress(module, "PS_LightSetDirection");
    api->LightSetColor     = (PS_LightSetColor_t)    GetProcAddress(module, "PS_LightSetColor");
    api->LightSetRadius    = (PS_LightSetRadius_t)   GetProcAddress(module, "PS_LightSetRadius");
    api->LightSetEnabled   = (PS_LightSetEnabled_t)  GetProcAddress(module, "PS_LightSetEnabled");
    api->LightDestroy      = (PS_LightDestroy_t)     GetProcAddress(module, "PS_LightDestroy");
    api->LightExists       = (PS_LightExists_t)      GetProcAddress(module, "PS_LightExists");
    api->LightGetCount     = (PS_LightGetCount_t)    GetProcAddress(module, "PS_LightGetCount");
    api->LightGetCapacity  = (PS_LightGetCapacity_t) GetProcAddress(module, "PS_LightGetCapacity");

    api->SetVehicleLightsEnabled = (PS_SetVehicleLightsEnabled_t)GetProcAddress(module, "PS_SetVehicleLightsEnabled");
    api->GetVehicleLightsEnabled = (PS_GetVehicleLightsEnabled_t)GetProcAddress(module, "PS_GetVehicleLightsEnabled");

    api->DeferredLightGetCount = (PS_DeferredLightGetCount_t)GetProcAddress(module, "PS_DeferredLightGetCount");
    api->DeferredLightGet      = (PS_DeferredLightGet_t)     GetProcAddress(module, "PS_DeferredLightGet");

    api->ShoreWavesSetOption   = (PS_ShoreWavesSetOption_t)  GetProcAddress(module, "PS_ShoreWavesSetOption");
    api->ShoreWavesGetOption   = (PS_ShoreWavesGetOption_t)  GetProcAddress(module, "PS_ShoreWavesGetOption");
    api->ShoreWavesResetOption = (PS_ShoreWavesResetOption_t)GetProcAddress(module, "PS_ShoreWavesResetOption");
    api->ShoreWavesIsActive    = (PS_ShoreWavesIsActive_t)   GetProcAddress(module, "PS_ShoreWavesIsActive");
    api->ShoreWavesGetWaveAt   = (PS_ShoreWavesGetWaveAt_t)  GetProcAddress(module, "PS_ShoreWavesGetWaveAt");

    api->GetVersion                 = (PS_GetVersion_t)                 GetProcAddress(module, "PS_GetVersion");
    api->IsInitialized              = (PS_IsInitialized_t)              GetProcAddress(module, "PS_IsInitialized");
    api->ReloadSettings             = (PS_ReloadSettings_t)             GetProcAddress(module, "PS_ReloadSettings");

    api->IsUsingDeferredRenderer    = (PS_IsUsingDeferredRenderer_t)    GetProcAddress(module, "PS_IsUsingDeferredRenderer");
    api->IsUsingDeferredLights      = (PS_IsUsingDeferredLights_t)      GetProcAddress(module, "PS_IsUsingDeferredLights");
    api->IsUsingGlobalReflections   = (PS_IsUsingGlobalReflections_t)   GetProcAddress(module, "PS_IsUsingGlobalReflections");
    api->IsUsingHDR                 = (PS_IsUsingHDR_t)                 GetProcAddress(module, "PS_IsUsingHDR");
    api->IsUsingReversedDepthBuffer = (PS_IsUsingReversedDepthBuffer_t) GetProcAddress(module, "PS_IsUsingReversedDepthBuffer");
    api->IsUsingGlobalShadows       = (PS_IsUsingGlobalShadows_t)       GetProcAddress(module, "PS_IsUsingGlobalShadows");
    api->IsUsingAnyShadows          = (PS_IsUsingAnyShadows_t)          GetProcAddress(module, "PS_IsUsingAnyShadows");
    api->GetWorldPipeline           = (PS_GetWorldPipeline_t)           GetProcAddress(module, "PS_GetWorldPipeline");
    api->GetVehiclePipeline         = (PS_GetVehiclePipeline_t)         GetProcAddress(module, "PS_GetVehiclePipeline");
    api->GetSkinPipeline            = (PS_GetSkinPipeline_t)            GetProcAddress(module, "PS_GetSkinPipeline");

    api->IsDeferredPass             = (PS_IsDeferredPass_t)             GetProcAddress(module, "PS_IsDeferredPass");
    api->IsForwardPass              = (PS_IsForwardPass_t)              GetProcAddress(module, "PS_IsForwardPass");
    api->IsMostCommonRenderCall     = (PS_IsMostCommonRenderCall_t)     GetProcAddress(module, "PS_IsMostCommonRenderCall");
    api->IsRenderingScene           = (PS_IsRenderingScene_t)           GetProcAddress(module, "PS_IsRenderingScene");
    api->IsRenderingPostFX          = (PS_IsRenderingPostFX_t)          GetProcAddress(module, "PS_IsRenderingPostFX");
    api->IsCapturingGlobalShadows   = (PS_IsCapturingGlobalShadows_t)   GetProcAddress(module, "PS_IsCapturingGlobalShadows");
    api->IsCapturingLocalShadows    = (PS_IsCapturingLocalShadows_t)    GetProcAddress(module, "PS_IsCapturingLocalShadows");
    api->IsCapturingSkylight        = (PS_IsCapturingSkylight_t)        GetProcAddress(module, "PS_IsCapturingSkylight");
    api->IsCapturingReflections     = (PS_IsCapturingReflections_t)     GetProcAddress(module, "PS_IsCapturingReflections");
    api->IsCapturingDepth           = (PS_IsCapturingDepth_t)           GetProcAddress(module, "PS_IsCapturingDepth");
    api->IsDepthCapturedThisFrame   = (PS_IsDepthCapturedThisFrame_t)   GetProcAddress(module, "PS_IsDepthCapturedThisFrame");

    api->GetGlobalShadowsInfluence  = (PS_GetGlobalShadowsInfluence_t)  GetProcAddress(module, "PS_GetGlobalShadowsInfluence");

    api->GetDepthBuffer             = (PS_GetDepthBuffer_t)             GetProcAddress(module, "PS_GetDepthBuffer");
    api->GetNormalsLayerBuffer      = (PS_GetNormalsLayerBuffer_t)      GetProcAddress(module, "PS_GetNormalsLayerBuffer");
    api->GetMotionVectorBuffer      = (PS_GetMotionVectorBuffer_t)      GetProcAddress(module, "PS_GetMotionVectorBuffer");
    api->GetShadowsMask             = (PS_GetShadowsMask_t)             GetProcAddress(module, "PS_GetShadowsMask");
    api->GetDeferredAlbedoBuffer    = (PS_GetDeferredAlbedoBuffer_t)    GetProcAddress(module, "PS_GetDeferredAlbedoBuffer");
    api->GetDeferredMaterialsBuffer = (PS_GetDeferredMaterialsBuffer_t) GetProcAddress(module, "PS_GetDeferredMaterialsBuffer");
    api->GetDeferredEmissiveBuffer  = (PS_GetDeferredEmissiveBuffer_t)  GetProcAddress(module, "PS_GetDeferredEmissiveBuffer");
    api->GetDeferredLightingBuffer  = (PS_GetDeferredLightingBuffer_t)  GetProcAddress(module, "PS_GetDeferredLightingBuffer");
    api->GetDeferredLightsBuffer    = (PS_GetDeferredLightsBuffer_t)    GetProcAddress(module, "PS_GetDeferredLightsBuffer");

    api->GetReflectionCubemap       = (PS_GetReflectionCubemap_t)       GetProcAddress(module, "PS_GetReflectionCubemap");
    api->GetReflectionPanorama      = (PS_GetReflectionPanorama_t)      GetProcAddress(module, "PS_GetReflectionPanorama");

    api->IsUsingDX12                = (PS_IsUsingDX12_t)                GetProcAddress(module, "PS_IsUsingDX12");

    return 1;
}

#endif // _WIN32

#ifdef __cplusplus
} // extern "C"
#endif

#endif // PROPERSHADERS_API_H
