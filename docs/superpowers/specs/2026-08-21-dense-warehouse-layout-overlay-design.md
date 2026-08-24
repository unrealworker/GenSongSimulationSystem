# Dense Warehouse Layout Overlay Design

## Goal

Provide a compact, top-of-warehouse visualization for dense warehouse generation. The visualization is intended to verify row/column direction, logical matrix occupancy, physical shelf gaps, and elevator positions without adding a text component to every slot or affecting shelf-controller lookup.

## Scope

The overlay belongs to `AGSSDenseWarehouseShelfGenerator` and uses the current `AnalysisResult`. Preview and real shelf generation use the same overlay data. The overlay is editor/runtime visible, has no collision or navigation effect, and is independently clearable.

## Visualization

The overlay is placed above the highest generated shelf level plus a configurable height offset. It is a top-view matrix made from horizontal and vertical line segments. Each logical intersection that exists in the analyzed layout gets one slot label in the form `Row_Column_Level` (for example `8_19_1`).

Line segments are batched through a small number of instanced components. Labels are lightweight reusable text-render components, created only for logical intersections that exist in the analysis, rather than for every possible matrix cell. Instances and labels are grouped by state so each state can have its own material/color:

- physical shelf segment exists, shown in configurable sky blue by default;
- logical occupancy exists but the physical segment is excluded or interrupted, shown in configurable light gray by default;
- elevator occupancy, shown in configurable orange by default;
- no logical occupancy, which is omitted.

Row and column direction are shown by horizontal and vertical line HISM components on the same top plane. Each intersection label remains visible for a logical slot even when its physical shelf segment is interrupted. Elevator intersections use a separate visual state. The overlay follows the analyzed world transforms, including map rotation and scale.

## API

Blueprint-callable functions on the dense generator:

- `GenerateDenseWarehouseLayoutOverlay`: build or refresh the overlay from the current successful analysis result.
- `ClearDenseWarehouseLayoutOverlay`: remove all overlay instances and hide the components.
- `SetDenseWarehouseLayoutOverlayVisible`: toggle visibility without rebuilding.

The overlay automatically refreshes after preview completion and after real shelf generation when a successful analysis exists. Re-analysis, preview clearing, and generator destruction clear or invalidate old instances.

## Configuration

Expose only parameters required for practical inspection: overlay height offset, line thickness, visibility, and configurable sky-blue, light-gray, and orange state colors/materials. All overlay components have collision disabled, do not affect navigation, and do not participate in shelf-controller data.

## Performance

Use a small fixed set of HISM components, one per visual state or line group. Build transforms in one pass from `AnalysisResult.Rows[].ColumnLayouts`, then call `AddInstances` in batches. No per-cell Actor or TextRenderComponent is spawned. Refreshing replaces instance buffers instead of accumulating components.

## Validation

Add automation coverage for:

- overlay components are created and hidden by default;
- a sparse row produces an omitted/missing physical state while preserving its logical cell;
- elevator occupancy is represented without changing mapped row/column indices;
- clear removes all instances and hides the overlay;
- preview and real generation call the same overlay refresh path.
