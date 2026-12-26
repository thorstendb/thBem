import { add, direction, distance, scale, tidy, tidyPoint } from "../geometry.ts";
import type { CircleShape, Point } from "../types.ts";
import { minimumRadius, type ShapeModule, xField, yField } from "./shape.ts";

export const circle: ShapeModule<CircleShape> = {
  label: "Circle",
  create: ([x, y], width, height) => ({ shape: "circle", x, y, radius: tidy(Math.min(width, height) / 2) }),
  center: (s) => [s.x, s.y],
  move(s, by) {
    const [x, y] = tidyPoint(add([s.x, s.y], by));
    return { ...s, x, y };
  },
  path: ({ x, y, radius: r }) => `M${x + r} ${y}A${r} ${r} 0 0 1 ${x - r} ${y}A${r} ${r} 0 0 1 ${x + r} ${y}Z`,
  outline: (s) => Array.from({ length: 24 }, (_, i): Point => add([s.x, s.y], scale(direction(i * 15), s.radius))),
  handles: (s) => [
    { at: [s.x + s.radius, s.y], hint: "Radius", drag: (to, size) => ({ ...s, radius: tidy(Math.max(distance(to, [s.x, s.y]), minimumRadius * size)) }) },
  ],
  fields: [xField(), yField(), { label: "Radius", get: (s) => s.radius, set: (s, radius) => ({ ...s, radius }) }],
};
