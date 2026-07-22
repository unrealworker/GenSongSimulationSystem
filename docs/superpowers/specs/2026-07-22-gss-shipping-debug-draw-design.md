# GSS Shipping Debug Draw Design

## Goal

Provide runtime debug drawing that remains functional in Win64 Shipping builds while keeping the calling style close to Unreal Engine's `DrawDebug*` helpers. The first version covers the eight shapes used most often by this project, supports C++ and Blueprint, is enabled by default, and is optimized for fewer than 1,000 generated line segments per World per frame.

The implementation must not include or call `DrawDebugHelpers.h`. In UE 5.4 those helpers are compiled to empty functions when `UE_ENABLE_DEBUG_DRAWING` is disabled in Shipping.

## Scope

The first version provides:

- `GSS_DrawDebugPoint`
- `GSS_DrawDebugLine`
- `GSS_DrawDebugBox`
- `GSS_DrawDebugSphere`
- `GSS_DrawDebugCircle`
- `GSS_DrawDebugCapsule`
- `GSS_DrawDebugDirectionalArrow`
- `GSS_DrawDebugCoordinateSystem`
- `GSS_FlushDebugDraw`

It also provides Blueprint-callable wrappers for the same operations and two runtime console commands used for packaged-build validation:

- `GSS.DebugDraw.SmokeTest`
- `GSS.DebugDraw.Flush`

Text, camera, cone, cylinder, frustum, plane, mesh, and solid-shape drawing are out of scope for this version.

## Selected Approach

Reuse the three `ULineBatchComponent` instances already owned and registered by each non-dedicated `UWorld`:

- `LineBatcher` for one-frame world-depth primitives
- `PersistentLineBatcher` for timed and permanent world-depth primitives
- `ForegroundLineBatcher` for foreground primitives

The GSS functions bypass the compile-time-disabled `DrawDebug*` layer and submit directly to these runtime components. `ULineBatchComponent` renders through the normal scene primitive path in Shipping; when `UE_ENABLE_DEBUG_DRAWING` is disabled, its proxy deliberately uses the normal PDI rather than the debug-only PDI.

All submitted primitives use one non-zero GSS batch ID. This lets `GSS_FlushDebugDraw` call `ClearBatch` on all three batchers without removing primitives owned by another system.

This approach does not create an Actor, World Subsystem, ticking object, or additional render component. With no GSS draw calls, it adds no per-frame work. A dedicated component or custom scene proxy would add lifecycle and render-thread complexity without a useful payoff at the stated peak of fewer than 1,000 line segments per frame.

## Source Layout

Add a focused directory rather than expanding the existing general-purpose function library:

```text
Source/GS_SimulationSystem/DebugDraw/
  GSS_DebugDraw.h
  GSS_DebugDraw.cpp
  GSS_DebugDrawBlueprintLibrary.h
  GSS_DebugDrawBlueprintLibrary.cpp
  GSS_DebugDrawSettings.h
  GSS_DebugDrawSettings.cpp
  Tests/GSS_DebugDrawTests.cpp
```

`GS_SimulationSystem.Build.cs` adds the `DeveloperSettings` dependency so budgets appear under Project Settings and serialize to `DefaultGame.ini`. The settings object has no Tick and is read through its class default object.

## C++ API

The public global functions use the Unreal `DrawDebug*` parameter order and defaults wherever the covered UE helper has a matching concept. C++ colors use `FColor`, rotations use `FQuat` or `FRotator` as appropriate, and depth priority remains `uint8` for source compatibility.

`GSS_DrawDebugBox` has both an axis-aligned overload and a rotated overload. `GSS_DrawDebugCircle` accepts the circle plane axes and the optional axis-cross display used by the UE helper. All shape functions expose `bPersistentLines`, `LifeTime`, `DepthPriority`, and `Thickness` where those values are meaningful. The point function exposes point size rather than thickness.

Expected replacement style:

```cpp
DrawDebugLine(World, Start, End, Color, false, 0.0f, 0, 2.0f);
GSS_DrawDebugLine(World, Start, End, Color, false, 0.0f, 0, 2.0f);
```

The header exports every global function with `GS_SIMULATIONSYSTEM_API` so project modules and plugins can call the implementation.

## Blueprint API

`UGSS_DebugDrawBlueprintLibrary` is a separate `UBlueprintFunctionLibrary`. Each node:

- is `BlueprintCallable` and is not marked `DevelopmentOnly`;
- accepts a hidden `WorldContextObject` using `meta=(WorldContext="WorldContextObject")`;
- uses `FLinearColor` and converts once to `FColor` at the C++ boundary;
- uses `FRotator` rather than `FQuat`;
- calls the public C++ function, so Blueprint and C++ share geometry, budgets, and error handling.

Blueprint depth selection uses `EGSSDebugDrawDepthPriority` with only `World` and `Foreground`. The wrapper converts the enum to `SDPG_World` or `SDPG_Foreground`. This prevents arbitrary byte values from entering the renderer.

## Lifetime and Routing Semantics

Routing matches UE's covered debug helpers:

- `DepthPriority == SDPG_Foreground` selects `ForegroundLineBatcher`.
- Otherwise, `bPersistentLines == true` or `LifeTime > 0` selects `PersistentLineBatcher`.
- All other calls select `LineBatcher`.

The stored lifetime is:

- `-1.0f` for permanent primitives;
- the positive `LifeTime` value for timed primitives;
- the selected transient batcher's `DefaultLifeTime` for one-frame primitives.

Foreground primitives follow UE behavior: the viewport flushes the foreground batcher every rendered frame, so foreground persistence is not supported even when `bPersistentLines` is true.

`GSS_FlushDebugDraw` clears the GSS batch ID from all three batchers. It does not call `Flush`, because that would remove content owned by other systems.

## Geometry Generation

Point and line submit directly through `DrawPoint` and `DrawLine` with the GSS batch ID.

Box, sphere, capsule, and directional arrow use the corresponding `ULineBatchComponent` batch methods after a deterministic segment-cost check. Circle and coordinate system use small inline arrays and one `DrawLines` call so each public call appends and dirties render state only once.

Shape segment inputs are clamped to `[4, MaxSegmentsPerShape]` before cost calculation or allocation. The geometry-cost calculation and submission use the same clamped value. A shape is either submitted completely or rejected completely; a budget limit never produces a partial sphere or capsule.

## Performance and Limits

The call path performs only:

1. game-thread and World validation;
2. batcher selection;
3. constant-time array-length budget checks;
4. geometry submission.

There are no locks because the API supports game-thread calls only. There is no per-call Actor search, subsystem lookup, delegate dispatch, or log output.

Default limits per World are:

| Limit | Default |
|---|---:|
| One-frame line segments | 4,096 |
| One-frame points | 1,024 |
| Active timed/permanent line segments | 8,192 |
| Active timed/permanent points | 2,048 |
| Segments parameter per curved shape | 64 |

Normal and foreground transient arrays are summed for the one-frame limit. Persistent arrays are checked for the active timed/permanent limit. Counts deliberately include primitives submitted by other systems to the same batchers. This is conservative, but guarantees the World does not exceed a configured limit through GSS submissions.

The implementation declares `STATGROUP_GSSDebugDraw` counters for submitted lines, submitted points, rejected calls, and rejected primitives. Counter macros compile away in Shipping configurations where Unreal stats are disabled. Rejection never emits one log message per call, avoiding a log-amplification performance problem.

## Validation and Failure Behavior

Every entry point returns without drawing when:

- it is called off the game thread;
- the World is null, invalid, tearing down, or a dedicated-server World;
- the selected batcher is null or unregistered;
- a position, axis, rotation, size, radius, height, thickness, or lifetime contains a non-finite value;
- a required size, radius, or height is non-positive;
- the complete primitive would exceed its budget.

An off-game-thread call also triggers a non-fatal `ensure` in builds where ensures are enabled. Shipping still performs the early return to prevent a render-data race. Expected invalid runtime input remains silent.

Degenerate circle axes are rejected rather than normalized into an arbitrary plane. A zero-length arrow is rejected. Box extents are treated as magnitudes so a negative component cannot invert individual edges.

## Automated Tests

Development-only UE automation tests create an isolated game World with registered line batchers and inspect the resulting `BatchedLines` and `BatchedPoints` arrays. Tests cover:

- all eight shapes and their expected primitive counts;
- color, thickness, rotation, depth priority, lifetime, and GSS batch ID;
- transient, timed, permanent, and foreground routing;
- invalid World and invalid geometry no-op behavior;
- minimum and maximum segment clamping;
- exact-budget acceptance and over-budget whole-call rejection;
- `GSS_FlushDebugDraw` removing only the GSS batch ID;
- at least one Blueprint-library wrapper calling the same core path.

The project must compile as `Development Editor` and `Shipping Game`.

## Shipping Package Acceptance Test

Compilation alone is not acceptance. The final verification packages the project for Win64 Shipping and launches the packaged executable with:

```text
-ExecCmds="GSS.DebugDraw.SmokeTest"
```

`GSS.DebugDraw.SmokeTest` is registered as a normal runtime console command, not a cheat or development-only command. When explicitly invoked with a valid game World and player camera, it draws a permanent arrangement of all eight supported primitives in front of the camera. It performs no work unless invoked. `GSS.DebugDraw.Flush` removes that arrangement.

Acceptance requires observing the point, line, box, sphere, circle, capsule, arrow, and coordinate axes in the actual Shipping executable. The run should also verify that `GSS.DebugDraw.Flush` removes only those GSS primitives and that the executable reports no render-thread or bounds errors.

If the packaged project's startup map does not provide a player camera, the smoke command reports one concise error and performs no submission; the test must then use a startup map with a valid local player rather than falling back to world-origin geometry that may not be visible.

## Non-Goals and Future Extension

The first version does not support worker-thread submission, network replication, category filtering, runtime enable/disable switches, text, filled geometry, or custom materials. Shipping drawing is enabled by default because every public call submits immediately when valid and within budget.

If future profiling shows sustained demand above 10,000 line segments per frame, the next architecture step is a dedicated GSS primitive component with game/render-thread double buffering. That change is intentionally deferred until measurements justify it.
