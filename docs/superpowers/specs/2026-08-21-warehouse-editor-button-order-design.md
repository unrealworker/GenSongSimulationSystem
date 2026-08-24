# Warehouse Editor Button Order Design

## Goal

Keep all warehouse generator `CallInEditor` buttons in the single `AGV货架生成` details category while presenting them in workflow order.

## Design

All editor-callable functions use the same `Category = "AGV货架生成"`. Ordering uses UE 5.4's native `DisplayPriority` function metadata, which `FObjectDetails::AddCallInEditorMethods` reads before building the button strip. Existing Chinese `DisplayName` values remain unchanged, so numeric ordering does not appear in button captions.

The priority order is: analysis, layer configuration/alignment, preview, real generation, cleanup, and layout overlay. Runtime Blueprint APIs and function names are unchanged.

## Validation

Run UnrealHeaderTool and build the Editor target. Confirm all reflected functions compile with `DisplayPriority` and no runtime source behavior changes.
