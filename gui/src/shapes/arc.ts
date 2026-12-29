import { add, angleOf, direction, distance, positiveAngle, scale, subtract, tidy, tidyAngle, tidyPoint } from "../geometry.ts";
import type { ArcShape, Point } from "../types.ts";
import { minimumRadius, minimumThickness, type ShapeModule, xField, yField } from "./shape.ts";

const center = (s: ArcShape): Point => [s.x, s.y];
const at = (s: ArcShape, radius: number, angle: number): Point => add(center(s), scale(direction(angle), radius));
/** The angle between start and end, always positive. */
export const sweep = (s: Pick<ArcShape, "start" | "end">): number => positiveAngle(s.end - s.start) || 360;

export const arc: ShapeModule<ArcShape> = {
  label: "Arc",
  create([x, y], width, height) {
    const size = Math.max(width, height);
    return { shape: "arc", x, y, radius: tidy(size * 0.45), thickness: tidy(size * 0.1), start: 0, end: 180 };
  },
  center,
  move(s, by) {
    const [x, y] = tidyPoint(add(center(s), by));
    return { ...s, x, y };
  },
  path(s) {
    const outer = s.radius + s.thickness / 2, inner = s.radius - s.thickness / 2, large = sweep(s) > 180 ? 1 : 0;
    const [a, b, c, d] = [at(s, outer, s.start), at(s, outer, s.end), at(s, inner, s.end), at(s, inner, s.start)];
    return `M${a.join(" ")}A${outer} ${outer} 0 ${large} 1 ${b.join(" ")}L${c.join(" ")}A${inner} ${inner} 0 ${large} 0 ${d.join(" ")}Z`;
  },
  outline(s) {
    const steps = Math.max(2, Math.ceil(sweep(s) / 15));
    const line = (radius: number) => Array.from({ length: steps + 1 }, (_, i) => at(s, radius, s.start + (sweep(s) * i) / steps));
    return [...line(s.radius + s.thickness / 2), ...line(s.radius - s.thickness / 2).reverse()];
  },
  handles: (s) => [
    { at: at(s, s.radius, s.start), hint: "Start", drag: (to) => ({ ...s, start: tidyAngle(positiveAngle(angleOf(subtract(to, center(s))))) }) },
    { at: at(s, s.radius, s.end), hint: "End", drag: (to) => ({ ...s, end: tidyAngle(positiveAngle(angleOf(subtract(to, center(s))))) }) },
    {
      at: at(s, s.radius, s.start + sweep(s) / 2),
      hint: "Radius",
      drag: (to, size) => ({ ...s, radius: tidy(Math.max(distance(to, center(s)), s.thickness / 2 + minimumRadius * size)) }),
    },
    {
      at: at(s, s.radius + s.thickness / 2, s.start + sweep(s) / 4),
      hint: "Thickness",
      drag(to, size) {
        const thickness = 2 * Math.abs(distance(to, center(s)) - s.radius);
        return { ...s, thickness: tidy(Math.min(Math.max(thickness, minimumThickness * size), 2 * (s.radius - minimumRadius * size))) };
      },
    },
  ],
  fields: [
    xField(),
    yField(),
    { label: "Radius", get: (s) => s.radius, set: (s, radius) => ({ ...s, radius }) },
    { label: "Thickness", get: (s) => s.thickness, set: (s, thickness) => ({ ...s, thickness }) },
    { label: "Start", unit: "°", get: (s) => s.start, set: (s, start) => ({ ...s, start }) },
    { label: "End", unit: "°", get: (s) => s.end, set: (s, end) => ({ ...s, end }) },
  ],
};
