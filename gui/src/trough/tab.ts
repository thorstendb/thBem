// The tab for the electrolytic trough.
import { solve } from "../server.ts";
import { createTab } from "../tab.ts";
import type { Model, Result } from "../types.ts";
import { Drawing, type Visible } from "./drawing.ts";
import { troughKind } from "./edit.ts";
import { Panel } from "./panel.ts";

export function troughTab(model: Model, changed: () => void) {
  const visible: Visible = { equipotentials: true, fieldLines: true };
  return createTab<Model, Result>({
    kind: troughKind,
    model,
    solve,
    label: "Trough with electrodes and lines",
    unit: "V",
    drawing: (svg, view) => new Drawing(svg, view, visible),
    panel: (root, editor, redraw) => new Panel(root, editor, visible, redraw),
  }, changed);
}
