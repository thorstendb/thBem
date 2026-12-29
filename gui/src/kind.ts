// What a tab has to know about its model so that editor, mouse and input fields can work with it. The tabs
// implement it in trough/edit.ts and magnets/edit.ts.
import { add, between, boundingBox, closestPart, distance, isInside, tidyPoint } from "./geometry.ts";
import type { Handle } from "./shapes/shape.ts";
import type { Point } from "./types.ts";

export interface Named { id: string }

/** Every function returns a new model and leaves the old one as it is. */
export interface Kind<M, I extends Named = Named> {
  find(model: M, id: string | null): I | undefined;
  /** Puts `item` in the place of the object `id`. */
  replace(model: M, id: string, item: I): M;
  remove(model: M, id: string): M;
  rename(model: M, id: string, name: string): M;
  /** `reach` is the distance from which objects may jump to a border. */
  moveItem(model: M, id: string, by: Point, reach: number): M;
  /** Marks of the selected object, or of the trough or window if nothing is selected. */
  handlesOf(model: M, id: string | null): Handle<M>[];
  /** Corners of the trough or window. All limits refer to its longer side. */
  frame(model: M): Point[];
}

/** The first free one of name1, name2, … */
export function newId(items: Named[], name: string): string {
  let number = 1;
  while (items.some(({ id }) => id === name + number)) ++number;
  return name + number;
}

/** The point in `frame` with the most space around it, and how much that is. */
export function freeSpot(frame: Point[], outlines: Point[][]): { at: Point; space: number } {
  const gap = (point: Point, line: Point[]) =>
    Math.min(...line.map((a, i) => { const b = line[(i + 1) % line.length]!; return distance(point, between(a, b, closestPart(point, a, b))); }));
  const { center, width, height } = boundingBox(frame);
  let best = { at: center, space: 0 };
  const steps = 20;
  for (let i = -steps + 1; i < steps; ++i) {
    for (let j = -steps + 1; j < steps; ++j) {
      const at = tidyPoint(add(center, [(i * width) / 2 / steps, (j * height) / 2 / steps]));
      if (!isInside(frame, at) || outlines.some((outline) => outline.length > 2 && isInside(outline, at))) continue;
      const space = Math.min(...[frame, ...outlines].map((line) => gap(at, line)));
      if (space > best.space * 1.001) best = { at, space };
    }
  }
  return best;
}
