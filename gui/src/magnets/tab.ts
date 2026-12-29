// The tab for the magnetic field.
import { solveMagnets } from "../server.ts";
import { createTab } from "../tab.ts";
import type { MagnetModel, MagnetResult } from "../types.ts";
import { Drawing, type Visible } from "./drawing.ts";
import { magnetsKind } from "./edit.ts";
import { Panel } from "./panel.ts";

export function magnetsTab(model: MagnetModel, changed: () => void) {
  const visible: Visible = { fieldLines: true };
  return createTab<MagnetModel, MagnetResult>({
    kind: magnetsKind,
    model,
    solve: solveMagnets,
    label: "Magnets with field lines",
    unit: "mT",
    drawing: (svg, view) => new Drawing(svg, view, visible),
    panel: (root, editor, redraw) => new Panel(root, editor, visible, redraw),
  }, changed);
}
