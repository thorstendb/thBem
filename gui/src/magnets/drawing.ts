// Draws magnets, iron, wires, probes and field lines.
import { Canvas, curve, element, formatNumber, plainNumber, stateOf, text, tooltip } from "../canvas.ts";
import type { Editor } from "../editor.ts";
import { add, direction, dot, scale, subtract } from "../geometry.ts";
import { rectangleCorners } from "../rectangle.ts";
import { sweep } from "../shapes/arc.ts";
import { moduleOf } from "../shapes/index.ts";
import { closedPath } from "../shapes/shape.ts";
import type { ArcShape, FieldProbe, Magnet, MagnetModel, MagnetResult, Path, Point, Wire } from "../types.ts";
import type { View } from "../view.ts";
import { arrowhead, arrowsOn, type Measured, measure, middleAcross, thinOut } from "./arrows.ts";
import { polesOf, shapeOf } from "./edit.ts";

const arrowSpacing = 170;  // pixels along a line
const arrowDistance = 24;  // pixels between arrows of different lines
const arrowSize = 9;
const needle = 30;         // length of the arrow at a probe

/** In millitesla, with four digits as long as that makes sense */
export function formatField(strength: number | undefined): string {
  if (strength === undefined) return "– mT";
  const digits = strength > 0 ? Math.min(Math.max(3 - Math.floor(Math.log10(strength)), 0), 3) : 0;
  return formatNumber(strength, digits) + " mT";
}
export const formatDirection = (angle: number | null | undefined): string => {
  if (angle === null || angle === undefined) return "–";
  const shown = formatNumber(angle, 1);
  return (shown === "−180.0" ? "180.0" : shown) + "°";
};

/** What is shown, apart from the model. Not saved. */
export interface Visible { fieldLines: boolean }

export class Drawing {
  readonly #canvas: Canvas;
  readonly #view: View;
  readonly #visible: Visible;
  /** The lines of a result with their lengths, for the arrows */
  readonly #measured = new WeakMap<Path, Measured>();

  constructor(svg: SVGSVGElement, view: View, visible: Visible) {
    this.#canvas = new Canvas(svg, view, "below bodies");
    this.#view = view;
    this.#visible = visible;
  }

  draw(editor: Editor<MagnetModel, MagnetResult>): void {
    const { model, result } = editor;
    const lines = this.#visible.fieldLines ? result?.fieldLines ?? [] : [];
    this.#canvas.lines([result, this.#visible.fieldLines], () => lines.map(({ path }) => element("path", { class: "flux", d: curve(path) })));
    this.#canvas.arrows([this.#arrows(lines.map(({ path }) => path))]);

    const state = stateOf(editor);
    const bodies: SVGElement[] = [], marks: SVGElement[] = [];

    for (const iron of model.obstacles) {
      const shape = shapeOf(iron);
      const strength = Math.min(Math.max(Math.log10(iron.permeability) / 3, 0), 1);  // 0: like air or less, 1: 1000 and more
      const hint = `${iron.id}: permeability ${iron.permeability}` + (iron.permeability === 0 ? ", superconductor" : "");
      bodies.push(element("path", { class: "obstacle body" + state(iron.id), "data-id": iron.id, style: `--part: ${(strength * 100).toFixed(1)}%`, d: moduleOf(shape).path(shape) }, tooltip(hint)));
    }
    model.magnets.forEach((magnet, i) => {
      bodies.push(this.#magnet(magnet, i, state(magnet.id)));
      marks.push(...this.#letters(magnet));
    });
    for (const wire of model.wires) {
      bodies.push(this.#wire(wire, state(wire.id)));
      // Away from the middle, because the wires of a coil lie on both sides of its core.
      const side = wire.y < (model.window.y ?? 0) ? -1 : 1, [x, y] = this.#view.toScreen([wire.x, wire.y + side * wire.radius]);
      marks.push(text([x, y - side * 11], plainNumber(wire.current) + " A", "label", "middle"));
    }
    for (const probe of model.probes) marks.push(...this.#probe(probe, result?.probes.find(({ id }) => id === probe.id), state(probe.id)));

    this.#canvas.bodies(element("path", { class: "frame" + state("window"), d: closedPath(rectangleCorners(model.window)) }), bodies);
    this.#canvas.marks(marks, editor);
  }

  #arrows(paths: Path[]): SVGElement {
    const spacing = this.#view.toLength(arrowSpacing);
    const arrows = paths.flatMap((path) => {
      let measured = this.#measured.get(path);
      if (!measured) this.#measured.set(path, (measured = measure(path)));
      return arrowsOn(measured, spacing);
    });
    const heads = thinOut(arrows, this.#view.toLength(arrowDistance)).map(({ at, along: [x, y] }) => arrowhead(this.#view.toScreen(at), [x, -y], arrowSize));
    return element("path", { class: "arrows", d: heads.join("") });
  }

  // --- Magnets ---

  /** One half for each pole. The magnetization of an arc runs along it, otherwise it is the same everywhere. */
  #magnet(magnet: Magnet, i: number, state: string): SVGElement {
    const shape = shapeOf(magnet), path = moduleOf(shape).path(shape);
    const [start, end] = magnet.remanence < 0 ? ["north", "south"] : ["south", "north"];
    const attributes = { class: "magnet body" + state, "data-id": magnet.id };
    const hint = tooltip(`${magnet.id}: ${plainNumber(magnet.remanence)} T`);
    if (shape.shape === "arc") {
      const half = shape.start + sweep(shape) / 2, module = moduleOf<ArcShape>(shape);
      return element("g", attributes, element("path", { class: start, d: module.path({ ...shape, end: half }) }), element("path", { class: end, d: module.path({ ...shape, start: half }) }), element("path", { class: "outline", d: path }), hint);
    }
    const { from, to } = extentOf(magnet), id = `poles${i}`;
    return element("g", attributes,
      element("linearGradient", { id, gradientUnits: "userSpaceOnUse", x1: from[0], y1: from[1], x2: to[0], y2: to[1] }, element("stop", { class: start, offset: 0.5 }), element("stop", { class: end, offset: 0.5 })),
      element("path", { class: "outline", fill: `url(#${id})`, d: path }), hint);
  }

  #letters(magnet: Magnet): SVGElement[] {
    const shape = shapeOf(magnet);
    let from: Point, to: Point;
    if (shape.shape === "arc") {
      const near = (part: number): Point => add([shape.x, shape.y], scale(direction(shape.start + sweep(shape) * part), shape.radius));
      [from, to] = [near(0.08), near(0.92)];
    } else {
      const { from: a, to: b } = extentOf(magnet), along = subtract(b, a), outline = moduleOf(shape).outline(shape);
      [from, to] = [middleAcross(outline, add(a, scale(along, 0.2)), along), middleAcross(outline, add(a, scale(along, 0.8)), along)];
    }
    const [first, last] = [this.#view.toScreen(from), this.#view.toScreen(to)];
    if (shape.shape !== "arc" && Math.hypot(...subtract(first, last)) < 18) return [];  // no space
    const [south, north] = magnet.remanence < 0 ? [last, first] : [first, last];
    return [text(south, "S", "pole", "middle"), text(north, "N", "pole", "middle")];
  }

  // --- Wires and probes ---

  /** The usual signs: the tip of an arrow comes out of the plane, its feathers go into it. */
  #wire(wire: Wire, state: string): SVGElement {
    const { x, y, radius } = wire, shape = shapeOf(wire), arm = radius * 0.5;
    const sign = wire.current > 0 ? [element("circle", { class: "sign", cx: x, cy: y, r: radius * 0.25 })]
      : wire.current < 0 ? [element("path", { class: "sign", d: `M${x - arm} ${y - arm}L${x + arm} ${y + arm}M${x - arm} ${y + arm}L${x + arm} ${y - arm}` })] : [];
    return element("g", { class: "wire body" + state, "data-id": wire.id }, element("path", { class: "outline", d: moduleOf(shape).path(shape) }), ...sign, tooltip(`${wire.id}: ${plainNumber(wire.current)} A`));
  }

  #probe(probe: FieldProbe, value: MagnetResult["probes"][number] | undefined, state: string): SVGElement[] {
    const at = this.#view.toScreen([probe.x, probe.y]), [cx, cy] = at, label = formatField(value?.strength);
    const marks: SVGElement[] = [];
    if (typeof value?.direction === "number") {
      const [a, b] = direction(value.direction), along: Point = [a, -b], tip = add(at, scale(along, needle));
      marks.push(element("path", { class: "needle", d: `M${at.join(" ")}L${tip.join(" ")}` }), element("path", { class: "needle head", d: arrowhead(tip, along, 11) }));
    }
    // The label is on the side to which the arrow does not point.
    const below = typeof value?.direction === "number" && value.direction > 5 && value.direction < 175;
    marks.push(element("circle", { class: "measure point" + state, "data-id": probe.id, cx, cy, r: 6 }, tooltip(`${probe.id}: ${label}, ${formatDirection(value?.direction)}`)));
    marks.push(text([cx, cy + (below ? 18 : -18)], label, "label measured", "middle"));
    return marks;
  }
}

/** The line from the outermost point at S to the one at N, through the middle of the magnet. Not for arcs. */
function extentOf(magnet: Magnet): { from: Point; to: Point } {
  const shape = shapeOf(magnet), along = direction(polesOf(magnet)), center = moduleOf(shape).center(shape);
  const reach = shape.shape === "circle" ? [-shape.radius, shape.radius] : moduleOf(shape).outline(shape).map((p) => dot(subtract(p, center), along));
  return { from: add(center, scale(along, Math.min(...reach))), to: add(center, scale(along, Math.max(...reach))) };
}
