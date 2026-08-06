# Blueprint Git History and Diff Design

## Goal

Provide an Unreal Editor workflow for inspecting Git history of a Blueprint asset and comparing two revisions with Unreal's native visual Blueprint Diff. The comparison must show graph nodes, pins, variables, component/default values, and other data supported by the engine's existing asset diff tools.

## Scope

The first version adds an Editor-only plugin named `GSSBlueprintGitDiff` with:

- a Content Browser context-menu entry for Blueprint assets;
- a history window listing commits that changed the selected asset path;
- selection of any two committed revisions, plus the current working copy;
- a Compare action that opens Unreal's native asset diff;
- clear errors for missing Git, missing revisions, invalid assets, or failed temporary loading.

It does not implement a custom Blueprint graph diff, commit/push/reset actions, merge resolution, or binary text diff rendering.

## Selected Approach

Use an Editor plugin with a small Slate UI and the Git command-line client. The plugin asks Git for structured, NUL-delimited history data and uses `git show <revision>:<repo-relative-path>` to materialize each selected `.uasset` into a temporary directory outside the project Content folder. The temporary packages are loaded through the Asset Registry and passed to the existing `FAssetToolsModule`/`IAssetTools::DiffAssets` path. The current working copy is represented by the checked-out package from the project Content folder.

This keeps runtime modules untouched, avoids changing the user's working tree, and reuses Unreal's version-aware Blueprint diff instead of attempting to reverse engineer `.uasset` serialization.

## User Experience

1. Right-click a Blueprint asset in the Content Browser and choose `Git History`.
2. The history window shows commit hash, short hash, author, date, subject, and whether the path exists in that revision.
3. Select two rows. A `Working Copy` row is available when the asset exists locally; it is selected by default against the newest matching commit when possible.
4. Press `Compare`. The plugin validates both revisions, materializes committed packages, loads them under unique transient package names, and opens the native Blueprint Diff.
5. Closing the diff releases loaded temporary packages and removes only the plugin's temporary directory.

The history window is non-modal so the user can keep the Content Browser visible. While Git or asset loading is running, controls are disabled and a status line reports progress.

## Source Layout

```text
Plugins/GSSBlueprintGitDiff/
  GSSBlueprintGitDiff.uplugin
  Source/GSSBlueprintGitDiff/
    GSSBlueprintGitDiff.Build.cs
    Public/GSSBlueprintGitDiffModule.h
    Private/GSSBlueprintGitDiffModule.cpp
    Private/GSSBlueprintGitHistoryService.h/.cpp
    Private/GSSBlueprintGitDiffWindow.h/.cpp
    Private/GSSBlueprintGitDiffCommands.h/.cpp
```

The module is `Editor`-only and depends on `Core`, `CoreUObject`, `Engine`, `AssetRegistry`, `AssetTools`, `BlueprintGraph`, `ContentBrowser`, `Projects`, `Slate`, `SlateCore`, and `UnrealEd`. The plugin is enabled for the Editor target only.

## Git Service

`FGSSBlueprintGitHistoryService` owns process execution and path validation. It resolves the repository root from the selected asset's absolute path, converts the asset path to a repository-relative slash path, and rejects paths outside the repository. History uses `git log --follow --format=... -- <path>`; revision contents use `git show <full-hash>:<path>`.

Git output is captured asynchronously through `FMonitoredProcess` so the editor remains responsive. Exit codes and stderr are retained for user-facing errors. Hashes and paths are passed as separate process arguments; no shell command string is built from user input.

## Temporary Asset Loading

Each compare operation receives a unique directory under the system temporary directory. Committed packages are written with their original filename and loaded with unique long package names rooted under `/GSSGitDiff/<GUID>/`. The service verifies that the materialized file is a valid package before loading. It never writes into `Content/`, never checks out revisions, and never overwrites the current package.

The cleanup path runs on success, cancellation, and window destruction. If a file cannot be removed, cleanup reports a warning but does not delete user files outside the generated directory.

## Native Diff Integration

After both `UObject` assets are loaded, the plugin calls the editor Asset Tools diff API with the two objects and their revision labels. Blueprint assets are opened through the standard Blueprint diff provider registered by Unreal Engine. The plugin does not compare serialized bytes and does not display a misleading text diff when the native provider is unavailable; it reports that the selected asset type cannot be diffed.

## Failure Behavior

- Git executable missing: show configuration guidance and the detected executable path.
- Asset is not inside the repository: disable history and explain the path limitation.
- Revision does not contain the path: keep the row visible but disable comparison for that pair.
- Working copy has unsaved editor changes: show a warning that Diff uses the saved package on disk.
- Current package is invalid or cannot load: abort without touching it.
- Git process, materialization, or load failure: retain the window and allow a new selection.
- Editor shutdown during a process: cancel the process and best-effort clean its generated directory.

## Validation

The plugin must compile as `Development Editor` for UE 5.4. Automated coverage targets the pure history/path parsing helpers and includes repository-root detection, path escaping/rejection, commit parsing, missing-path handling, and process error mapping. Manual editor acceptance verifies:

- history opens from a Blueprint Content Browser context menu;
- two revisions open the native Blueprint Diff and show graph/data changes;
- working-copy versus commit comparison works without checkout;
- unrelated user modifications remain untouched;
- temporary files are cleaned after closing the diff.

## Non-Goals and Future Extension

The first version does not support arbitrary non-Blueprint assets, Git LFS hydration, remote commit fetching, three-way merge, or writing a selected revision back into the project. These can be added after the two-revision Blueprint workflow is stable.
