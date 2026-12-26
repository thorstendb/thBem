import { add, boundingBox, middle, subtract, tidyPoint } from "../geometry.ts";
import type { Point, PolygonShape } from "../types.ts";
import { closedPath, type Handle, type ShapeModule } from "./shape.ts";

/** Marks for the corners and between them. `apply` gets the changed list of corners. */
export function cornerHandles<S>(points: Point[], apply: (points: Point[]) => S): Handle<S>[] {
  const corners = points.map((at, i): Handle<S> => ({
    at,
    hint: points.length > 3 ? "Corner. Double-click to remove it" : "Corner",
    drag: (to) => apply(points.with(i, tidyPoint(to))),
    ...(points.length > 3 && { remove: () => apply(points.toSpliced(i, 1)) }),
  }));
  const between = points.map((p, i): Handle<S> => ({
    at: middle(p, points[(i + 1) % points.length]!),
    hint: "Drag to add a corner",
    adds: true,
    drag: (to) => apply(points.toSpliced(i + 1, 0, tidyPoint(to))),
  }));
  return [...corners, ...between];
}

export const polygon: ShapeModule<PolygonShape> = {
  label: "Free shape",
  create([x, y], width, height) {
    const a = width / 2, b = height / 2;
    return { shape: "polygon", points: ([[x - a, y - b], [x + a, y - b], [x + a, y + b], [x - a, y + b]] as Point[]).map(tidyPoint) };
  },
  center: (s) => boundingBox(s.points).center,
  move: (s, by) => ({ ...s, points: s.points.map((p) => tidyPoint(add(p, by))) }),
  path: (s) => closedPath(s.points),
  outline: (s) => s.points,
  handles: (s) => cornerHandles(s.points, (points) => ({ ...s, points })),
  fields: [
    { label: "x", get: (s) => boundingBox(s.points).center[0], set: (s, x) => polygon.move(s, subtract([x, 0], [boundingBox(s.points).center[0], 0])) },
    { label: "y", get: (s) => boundingBox(s.points).center[1], set: (s, y) => polygon.move(s, subtract([0, y], [0, boundingBox(s.points).center[1]])) },
  ],
};
