# AGV Road Material Generation Design

## Problem

When `AAGVMapManager` creates a new `AGVMapActorBase`, the road HISM already has its constructor-time material. The first generation captures that material into the persistent visual config, and road material resolution then prefers the captured value over the manager's `GenerateConfig.Mat_Road`. A configured road material can therefore be ignored and the generated lines show the default color.

## Design

Road material resolution will have an explicit mode:

- Initial map generation prefers the manager/actor `GenerateConfig.Mat_Road`.
- Rebuilding an existing generated actor prefers its persisted road visual, preserving editor-authored mesh/material overrides.
- If the preferred source is unavailable, resolution falls back to the other source, the component's current material, and finally the plugin fallback asset.

The plugin constructors no longer seed `Mat_Road` or `HISM_Road` with the point material. The existing point material remains the final fallback asset when no road material is configured. The mode is passed only at the two existing resolution call sites, keeping the behavior local and avoiding changes to Blueprint-facing data structures. Existing point and route-highlight material behavior remains unchanged.

## Verification

Inspect both initial-build and current-state-rebuild call paths to verify their preference flags, then run the available Unreal project build/test command if the local environment provides one. The relevant generated component must receive the resolved material before instances are added.
