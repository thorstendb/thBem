// Selecting, dragging and zooming with mouse, pen or finger.
import { find, handlesOf, moveItem } from "./edit.ts";
import type { Editor } from "./editor.ts";
import { add, distance, subtract } from "./geometry.ts";
import type { Handle } from "./shapes/shape.ts";
import { sizeOf } from "./trough.ts";
import type { Model, Point } from "./types.ts";
import type { View } from "./view.ts";

/** Every drag starts from the model at its beginning, so moving back restores everything. */
type Drag = { kind: "handle"; handle: Handle<Model> } | { kind: "item"; id: string } | { kind: "view" };

const clickRadius = 3;           // pixels that the mouse may move during a click
const doubleClickTime = 400;     // milliseconds
const probeReach = 8;            // pixels from which probes jump to the wall

export function listenToMouse(svg: SVGSVGElement, editor: Editor, view: View, redraw: () => void, dragEnded: () => void): void {
  let drag: Drag | null = null;
  let start: Point = [0, 0], last: Point = [0, 0], model = editor.model, moved = false, pointer = 0;
  let lastClick = { handle: -1, time: 0 };

  const position = (event: MouseEvent): Point => {
    const box = svg.getBoundingClientRect();
    return [event.clientX - box.left, event.clientY - box.top];
  };

  svg.addEventListener("pointerdown", (event) => {
    if (event.button !== 0 || drag) return;
    // Lines may lie on top of the object that is meant.
    const hits = document.elementsFromPoint(event.clientX, event.clientY);
    const topmost = (name: string) => hits.map((hit) => hit.closest(`[${name}]`)?.getAttribute(name)).find((value) => value != null);
    const handleNumber = topmost("data-handle"), id = topmost("data-id");
    start = last = position(event);
    model = editor.model;
    moved = false;
    pointer = event.pointerId;
    svg.setPointerCapture(pointer);
    if (handleNumber) {
      const handle = handlesOf(model, editor.selected)[Number(handleNumber)];
      if (!handle) return;
      const again = lastClick.handle === Number(handleNumber) && event.timeStamp - lastClick.time < doubleClickTime;
      lastClick = { handle: Number(handleNumber), time: event.timeStamp };
      if (again && handle.remove) return editor.change(handle.remove());
      drag = { kind: "handle", handle };
    } else if (id) {
      editor.select(id);
      drag = { kind: "item", id };
    } else {
      drag = { kind: "view" };
    }
  });

  svg.addEventListener("pointermove", (event) => {
    if (!drag || event.pointerId !== pointer) return;
    const now = position(event);
    if (!moved && distance(now, start) < clickRadius) return;
    moved = true;
    svg.classList.add("dragging");
    const by = subtract(view.toModel(now), view.toModel(start));
    if (drag.kind === "view") {
      view.pan(subtract(now, last));
      redraw();
    } else if (drag.kind === "handle") {
      editor.change(drag.handle.drag(view.round(add(drag.handle.at, by)), sizeOf(model.trough)), drag);
    } else if (find(model, drag.id)) {
      editor.change(moveItem(model, drag.id, view.round(by), view.toLength(probeReach)), drag);
    }
    last = now;
  });

  const end = (event: PointerEvent) => {
    if (!drag || event.pointerId !== pointer) return;
    if (drag.kind === "view" && !moved) editor.select(null);
    drag = null;
    svg.classList.remove("dragging");
    if (moved) dragEnded();
  };
  svg.addEventListener("pointerup", end);
  svg.addEventListener("pointercancel", end);

  svg.addEventListener("wheel", (event) => {
    event.preventDefault();
    if (drag) return;
    const pixels = event.deltaY * (event.deltaMode === WheelEvent.DOM_DELTA_LINE ? 16 : 1);
    view.zoom(position(event), Math.exp(-Math.max(-200, Math.min(200, pixels)) * (event.ctrlKey ? 0.01 : 0.002)));
    redraw();
  }, { passive: false });
}
