// What the drawings of all tabs have in common. Every object and every handle is an SVG element of its own;
// the attributes data-id and data-handle tell mouse.ts what was hit.
import type { Editor } from "./editor.ts";
import { add } from "./geometry.ts";
import { moduleOf } from "./shapes/index.ts";
import type { Handle } from "./shapes/shape.ts";
import type { Path, Point, Shape } from "./types.ts";
import type { View } from "./view.ts";

type Attributes = Record<string, string | number | undefined>;

export function element(name: string, attributes: Attributes, ...children: (SVGElement | string)[]): SVGElement {
  const result = document.createElementNS("http://www.w3.org/2000/svg", name);
  for (const [key, value] of Object.entries(attributes)) if (value !== undefined) result.setAttribute(key, String(value));
  result.append(...children);
  return result;
}
export const tooltip = (text: string): SVGElement => element("title", {}, text);

export const curve = (path: Path): string => path.map((p, i) => (i === 0 ? "M" : i === 1 ? "C" : "") + p.join(" ")).join(" ");

/** With a real minus sign, and without one if nothing but zeros is left */
export function formatNumber(value: number, digits: number): string {
  const text = value.toFixed(digits);
  return Number(text) === 0 ? text.replace("-", "") : text.replace("-", "−");
}
/** All digits */
export const plainNumber = (value: number): string => String(value).replace("-", "−");

export const text = ([x, y]: Point, content: string, kind: string, anchor = "start"): SVGElement =>
  element("text", { class: kind, x, y, "text-anchor": anchor, "dominant-baseline": "central" }, content);

/** The layers of a drawing. Frame, bodies and lines are in coordinates of the model, everything else in pixels. */
export class Canvas {
  readonly view: View;
  readonly #frame = element("g", {});
  readonly #bodies = element("g", {});
  readonly #lines = element("g", {});
  readonly #arrows = element("g", {});
  readonly #marks = element("g", {});
  #drawn: unknown[] = [];

  /** Bodies are translucent, so lines below them can still be seen. */
  constructor(svg: SVGSVGElement, view: View, lines: "above bodies" | "below bodies") {
    this.view = view;
    const [below, above] = lines === "above bodies" ? [[this.#bodies], []] : [[], [this.#bodies]];
    svg.append(this.#frame, ...below, this.#lines, this.#arrows, ...above, this.#marks);
  }

  /** Lines take long to draw. `draw` is only called if one of the values it depends on has changed. */
  lines(dependsOn: unknown[], draw: () => SVGElement[]): void {
    this.#lines.setAttribute("transform", this.view.transform);
    if (dependsOn.length === this.#drawn.length && dependsOn.every((value, i) => value === this.#drawn[i])) return;
    this.#drawn = dependsOn;
    this.#lines.replaceChildren(...draw());
  }

  /** Arrowheads on the lines, in pixels */
  arrows(arrows: SVGElement[]): void { this.#arrows.replaceChildren(...arrows); }

  bodies(frame: SVGElement, bodies: SVGElement[]): void {
    for (const layer of [this.#frame, this.#bodies]) layer.setAttribute("transform", this.view.transform);
    this.#frame.replaceChildren(frame);
    this.#bodies.replaceChildren(...bodies);
  }

  /** Points and labels in pixels, and the handles of the selected object. */
  marks<M, R>(marks: SVGElement[], { kind, model, selected }: Editor<M, R>): void {
    const handles = kind.handlesOf(model, selected).map((handle, i) => this.#handle(handle, i)).reverse();  // the first ones on top
    // The handles of the frame must not cover probes on it, those of an object lie on top of everything.
    this.#marks.replaceChildren(...(selected === null ? [...handles, ...marks] : [...marks, ...handles]));
  }

  #handle<M>({ at, adds, hint }: Handle<M>, i: number): SVGElement {
    const [cx, cy] = this.view.toScreen(at);
    return element("g", { class: "handle" + (adds ? " adds" : ""), "data-handle": i }, element("circle", { class: "hit", cx, cy, r: 11 }), element("circle", { cx, cy, r: adds ? 3.5 : 5 }), tooltip(hint));
  }

  /** A label at the upper right of a shape */
  labelBeside(shape: Shape, content: string, kind: string): SVGElement {
    const upperRight = moduleOf(shape).outline(shape).reduce((best, p) => (p[0] + p[1] > best[0] + best[1] ? p : best));
    return text(add(this.view.toScreen(upperRight), [6, -6]), content, kind);
  }
}

/** Marks the selected object and those with an error. */
export function stateOf<M, R>({ selected, failure }: Editor<M, R>): (id: string) => string {
  const wrong = new Set(failure?.objects);
  return (id) => (id === selected ? " selected" : "") + (wrong.has(id) ? " wrong" : "");
}
