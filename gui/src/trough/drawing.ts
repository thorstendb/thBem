// Draws the trough with its electrodes, obstacles, lines and measured values.
import { Canvas, curve, element, formatNumber, plainNumber, stateOf, text, tooltip } from "../canvas.ts";
import type { Editor } from "../editor.ts";
import { add, boundingBox, middle, scale, subtract } from "../geometry.ts";
import { moduleOf } from "../shapes/index.ts";
import type { Electrode, Model, Point, Result } from "../types.ts";
import type { View } from "../view.ts";
import { isOnEdge, type Item, shapeOf } from "./edit.ts";
import { corners, endsOf, troughPath } from "./trough.ts";

export const formatVoltage = (voltage: number | null | undefined, digits = 2): string =>
  (voltage === null || voltage === undefined ? "–" : formatNumber(voltage, digits)) + " V";

/** What is shown, apart from the model. Not saved. */
export interface Visible { equipotentials: boolean; fieldLines: boolean }

export class Drawing {
  readonly #canvas: Canvas;
  readonly #view: View;
  readonly #visible: Visible;

  constructor(svg: SVGSVGElement, view: View, visible: Visible) {
    this.#canvas = new Canvas(svg, view, "above bodies");
    this.#view = view;
    this.#visible = visible;
  }

  draw(editor: Editor<Model, Result>): void {
    const { model, result } = editor;
    const { equipotentials, fieldLines } = this.#visible;

    const voltages = model.electrodes.flatMap((e) => (e.role === "supply" && e.voltage !== null ? [e.voltage] : []));
    const lowest = Math.min(...voltages), range = Math.max(...voltages) - lowest;
    // Results are relative to the reference electrode, the voltages in the model are not.
    const shift = this.#shift(model, result);
    const color = (voltage: number) => `--part: ${range > 0 ? (Math.min(Math.max((voltage - lowest) / range, 0), 1) * 100).toFixed(1) : 50}%`;

    this.#canvas.lines([result, equipotentials, fieldLines, lowest, range, shift], () => {
      const lines: SVGElement[] = [];
      if (result && fieldLines) for (const line of result.fieldLines) lines.push(element("path", { class: "field-line", d: curve(line.path) }));
      if (result && equipotentials) {
        for (const { voltage, path } of result.equipotentials) {
          const d = curve(path);
          lines.push(element("g", { class: "equipotential", style: color(voltage + shift) }, element("path", { d }), element("path", { class: "hit", d }), tooltip(formatVoltage(voltage))));
        }
      }
      return lines;
    });

    const state = stateOf(editor);
    const bodies: SVGElement[] = [], marks: SVGElement[] = [], labels: SVGElement[] = [];
    const measured = new Map(result?.electrodes.map((e) => [e.id, e.voltage]));

    const item = (object: Item, kind: string, hint: string, style?: string) => {
      const attributes = { class: kind + state(object.id), "data-id": object.id, style };
      if (isOnEdge(object)) {
        const ends = endsOf(model.trough, object);
        if (ends) bodies.push(element("path", { ...attributes, class: attributes.class + " edge", d: `M${ends[0].join(" ")}L${ends[1].join(" ")}` }, tooltip(hint)));
        return;
      }
      const shape = shapeOf(object);
      if (shape.shape !== "point") return void bodies.push(element("path", { ...attributes, class: attributes.class + " body", d: moduleOf(shape).path(shape) }, tooltip(hint)));
      const [cx, cy] = this.#view.toScreen([shape.x, shape.y]);
      marks.push(element("circle", { ...attributes, class: attributes.class + " point", cx, cy, r: 6 }, tooltip(hint)));
    };

    for (const obstacle of model.obstacles) {
      const strength = obstacle.conductivity / (obstacle.conductivity + 1);  // 0: insulates, 1/2: like water
      item(obstacle, "obstacle", `${obstacle.id}: conductivity ${obstacle.conductivity}`, `--part: ${(strength * 100).toFixed(1)}%`);
    }
    for (const electrode of model.electrodes) {
      if (electrode.role === "supply") {
        const known = electrode.voltage !== null;
        const label = known ? plainNumber(electrode.voltage!) + " V" : "no voltage";
        item(electrode, known ? "supply" : "supply unknown", `${electrode.id}: ${label}`, known ? color(electrode.voltage!) : undefined);
        labels.push(...this.#label(model, electrode, label, "label"));
      } else {
        const label = formatVoltage(measured.get(electrode.id));
        item(electrode, "measure", `${electrode.id}: ${label}`);
        labels.push(...this.#label(model, electrode, label, "label measured"));
      }
    }
    this.#canvas.bodies(element("path", { class: "frame" + state("trough"), d: troughPath(model.trough) }), bodies);
    this.#canvas.marks([...marks, ...labels], editor);
  }

  /** Voltage of the reference electrode relative to the zero of the model. */
  #shift(model: Model, result: Result | null): number {
    for (const electrode of model.electrodes) {
      if (electrode.role !== "supply" || electrode.voltage === null) continue;
      const shown = result?.electrodes.find((e) => e.id === electrode.id)?.voltage;
      if (typeof shown === "number") return electrode.voltage - shown;
    }
    return 0;
  }

  /** Next to the object, for electrodes on the wall outside of the trough. */
  #label(model: Model, electrode: Electrode, content: string, kind: string): SVGElement[] {
    if (isOnEdge(electrode)) {
      const ends = endsOf(model.trough, electrode);
      if (!ends) return [];
      const [a, b] = ends.map((p) => this.#view.toScreen(p)) as [Point, Point];
      const along = subtract(b, a), length = Math.hypot(...along) || 1;
      const outward: Point = [-along[1] / length, along[0] / length];  // y points down on the screen
      return [text(add(middle(a, b), scale(outward, 16)), content, kind, Math.abs(outward[0]) < 0.5 ? "middle" : outward[0] > 0 ? "start" : "end")];
    }
    const shape = shapeOf(electrode);
    if (shape.shape !== "point") return [this.#canvas.labelBeside(shape, content, kind)];
    const [x, y] = this.#view.toScreen([shape.x, shape.y]);
    const above = shape.y <= boundingBox(corners(model.trough)).center[1];
    return [text([x + 10, y + (above ? -13 : 13)], content, kind)];
  }
}
