// Draws model and result as SVG. Every object and every handle is an element of its own; the attributes
// data-id and data-handle tell mouse.ts what was hit.
import { handlesOf, isOnEdge, type Item, shapeOf } from "./edit.ts";
import type { Editor } from "./editor.ts";
import { add, boundingBox, middle, scale, subtract } from "./geometry.ts";
import { moduleOf } from "./shapes/index.ts";
import type { Electrode, Path, Point } from "./types.ts";
import { corners, endsOf, troughPath } from "./trough.ts";
import type { View } from "./view.ts";

type Attributes = Record<string, string | number | undefined>;

function element(name: string, attributes: Attributes, ...children: (SVGElement | string)[]): SVGElement {
  const result = document.createElementNS("http://www.w3.org/2000/svg", name);
  for (const [key, value] of Object.entries(attributes)) if (value !== undefined) result.setAttribute(key, String(value));
  result.append(...children);
  return result;
}
const tooltip = (text: string): SVGElement => element("title", {}, text);

const curve = (path: Path): string => path.map((p, i) => (i === 0 ? "M" : i === 1 ? "C" : "") + p.join(" ")).join(" ");

export const formatVoltage = (voltage: number | null | undefined, digits = 2): string => {
  if (voltage === null || voltage === undefined) return "– V";
  const text = voltage.toFixed(digits);
  return (Number(text) === 0 ? text.replace("-", "") : text.replace("-", "−")) + " V";
};
const short = (voltage: number): string => String(voltage).replace("-", "−") + " V";

/** What is shown, apart from the model. Not saved. */
export interface Visible { equipotentials: boolean; fieldLines: boolean }

export class Drawing {
  readonly #lines = element("g", {});
  readonly #bodies = element("g", {});
  readonly #marks = element("g", {});  // in pixels: points, labels, handles
  readonly #view: View;
  #drawn: unknown[] = [];

  constructor(svg: SVGSVGElement, view: View) {
    this.#view = view;
    svg.append(this.#bodies, this.#lines, this.#marks);
  }

  draw(editor: Editor, visible: Visible): void {
    const { model, result, failure, selected } = editor;
    for (const group of [this.#lines, this.#bodies]) group.setAttribute("transform", this.#view.transform);

    const voltages = model.electrodes.flatMap((e) => (e.role === "supply" && e.voltage !== null ? [e.voltage] : []));
    const lowest = Math.min(...voltages), range = Math.max(...voltages) - lowest;
    // Results are relative to the reference electrode, the voltages in the model are not.
    const shift = this.#shift(editor);
    const color = (voltage: number) => `--part: ${range > 0 ? (Math.min(Math.max((voltage - lowest) / range, 0), 1) * 100).toFixed(1) : 50}%`;

    const drawn = [result, visible.equipotentials, visible.fieldLines, lowest, range, shift];
    if (drawn.some((value, i) => value !== this.#drawn[i])) {
      this.#drawn = drawn;
      this.#lines.replaceChildren();
      if (result && visible.fieldLines) for (const line of result.fieldLines) this.#lines.append(element("path", { class: "field-line", d: curve(line.path) }));
      if (result && visible.equipotentials) {
        for (const { voltage, path } of result.equipotentials) {
          const d = curve(path);
          this.#lines.append(element("g", { class: "equipotential", style: color(voltage + shift) }, element("path", { d }), element("path", { class: "hit", d }), tooltip(formatVoltage(voltage))));
        }
      }
    }

    const wrong = new Set(failure?.objects);
    const state = (id: string) => (id === selected ? " selected" : "") + (wrong.has(id) ? " wrong" : "");
    const bodies: SVGElement[] = [element("path", { class: "trough" + (wrong.has("trough") ? " wrong" : ""), d: troughPath(model.trough) })];
    const marks: SVGElement[] = [];
    const measured = new Map(result?.electrodes.map((e) => [e.id, e.voltage]));

    const item = (object: Item, kind: string, text: string, style?: string) => {
      const attributes = { class: kind + state(object.id), "data-id": object.id, style };
      if (isOnEdge(object)) {
        const ends = endsOf(model.trough, object);
        if (ends) bodies.push(element("path", { ...attributes, class: attributes.class + " edge", d: `M${ends[0].join(" ")}L${ends[1].join(" ")}` }, tooltip(text)));
        return;
      }
      const shape = shapeOf(object);
      if (shape.shape !== "point") return void bodies.push(element("path", { ...attributes, class: attributes.class + " body", d: moduleOf(shape).path(shape) }, tooltip(text)));
      const [cx, cy] = this.#view.toScreen([shape.x, shape.y]);
      marks.push(element("circle", { ...attributes, class: attributes.class + " point", cx, cy, r: 6 }, tooltip(text)));
    };

    for (const obstacle of model.obstacles) {
      const strength = obstacle.conductivity / (obstacle.conductivity + 1);  // 0: insulates, 1/2: like water
      item(obstacle, "obstacle", `${obstacle.id}: conductivity ${obstacle.conductivity}`, `--part: ${(strength * 100).toFixed(1)}%`);
    }
    const labels: SVGElement[] = [];
    for (const electrode of model.electrodes) {
      if (electrode.role === "supply") {
        const known = electrode.voltage !== null;
        const text = known ? short(electrode.voltage!) : "no voltage";
        item(electrode, known ? "supply" : "supply unknown", `${electrode.id}: ${text}`, known ? color(electrode.voltage!) : undefined);
        labels.push(...this.#label(editor, electrode, text, "label"));
      } else {
        const text = formatVoltage(measured.get(electrode.id));
        item(electrode, "measure", `${electrode.id}: ${text}`);
        labels.push(...this.#label(editor, electrode, text, "label measured"));
      }
    }

    const handles = handlesOf(model, selected).map((handle, i) => ({ handle, i })).reverse().map(({ handle, i }) => {  // the first ones on top
      const [x, y] = this.#view.toScreen(handle.at);
      const r = handle.adds ? 3.5 : 5;
      return element("g", { class: "handle" + (handle.adds ? " adds" : ""), "data-handle": i }, element("circle", { class: "hit", cx: x, cy: y, r: 11 }), element("circle", { cx: x, cy: y, r }), tooltip(handle.hint));
    });
    this.#bodies.replaceChildren(...bodies);
    // The handles of the trough must not cover probes on the wall, those of an object lie on top of everything.
    this.#marks.replaceChildren(...(selected === null ? [...handles, ...marks, ...labels] : [...marks, ...labels, ...handles]));
  }

  /** Voltage of the reference electrode relative to the zero of the model. */
  #shift({ model, result }: Editor): number {
    for (const electrode of model.electrodes) {
      if (electrode.role !== "supply" || electrode.voltage === null) continue;
      const shown = result?.electrodes.find((e) => e.id === electrode.id)?.voltage;
      if (typeof shown === "number") return electrode.voltage - shown;
    }
    return 0;
  }

  /** Next to the object, for electrodes on the wall outside of the trough. */
  #label({ model }: Editor, electrode: Electrode, text: string, kind: string): SVGElement[] {
    const put = ([x, y]: Point, anchor: string) => [element("text", { class: kind, x, y, "text-anchor": anchor, "dominant-baseline": "central" }, text)];
    if (isOnEdge(electrode)) {
      const ends = endsOf(model.trough, electrode);
      if (!ends) return [];
      const [a, b] = ends.map((p) => this.#view.toScreen(p)) as [Point, Point];
      const along = subtract(b, a), length = Math.hypot(...along) || 1;
      const outward: Point = [-along[1] / length, along[0] / length];  // y points down on the screen
      return put(add(middle(a, b), scale(outward, 16)), Math.abs(outward[0]) < 0.5 ? "middle" : outward[0] > 0 ? "start" : "end");
    }
    const shape = shapeOf(electrode);
    if (shape.shape === "point") {
      const [x, y] = this.#view.toScreen([shape.x, shape.y]);
      const above = shape.y <= boundingBox(corners(model.trough)).center[1];
      return put([x + 10, y + (above ? -13 : 13)], "start");
    }
    const upperRight = moduleOf(shape).outline(shape).reduce((best, p) => (p[0] + p[1] > best[0] + best[1] ? p : best));
    return put(add(this.#view.toScreen(upperRight), [6, -6]), "start");
  }
}
