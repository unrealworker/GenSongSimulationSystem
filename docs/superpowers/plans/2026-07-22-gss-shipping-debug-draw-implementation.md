# GSS Shipping Debug Draw Implementation Plan

## Objective

Implement the approved Shipping-capable debug drawing design, verify behavior with automation tests, then prove visibility in an actual Win64 Shipping package.

## Tasks

1. Add `DeveloperSettings` to the game module and create `UGSS_DebugDrawSettings` with the approved limits.
2. Add the exported C++ API, shared validation/routing, exact segment-cost budget checks, GSS batch ID, stats, and flush support.
3. Implement the eight shapes without including or calling `DrawDebugHelpers`.
4. Add the Blueprint function library and the two Shipping-safe console commands.
5. Add development automation tests for geometry, routing, limits, invalid input, Blueprint forwarding, and flush isolation.
6. Build `GS_SimulationSystemEditor Win64 Development` and run the focused automation tests.
7. Build and package `GS_SimulationSystem Win64 Shipping`.
8. Launch the packaged executable with `GSS.DebugDraw.SmokeTest`, capture the rendered result, and inspect all eight shapes.

## Verification Gates

- No new compile error or warning in the touched code.
- Focused automation tests pass.
- Shipping target links without `DrawDebugHelpers` symbols.
- The packaged Shipping executable visibly renders the smoke-test shapes.
- Existing unrelated worktree changes remain untouched.
