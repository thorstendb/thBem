import { add, angleOf, direction, distance, fromFrame, middle, scale, subtract, tidy, tidyAngle, tidyPoint, toFrame } from "../geometry.ts";
import type { Point, RodShape } from "../types.ts";
import { closedPath, type Handle, minimumThickness, type ShapeModule, xField, yField } from "./shape.ts";

const center = (s: RodShape): Point => [s.x, s.y];
const corners = (s: RodShape): Point[] => {
  const a = s.length / 2, b = s.thickness / 2;
  return ([[-a, -b], [a, -b], [a, b], [-a, b]] as Point[]).map((p) => fromFrame(p, center(s), s.angle ?? 0));
};

/** Dragging one end leaves the other one where it is. `sign` is 1 for the end the angle points to. */
function endHandle(s: RodShape, sign: 1 | -1): Handle<RodShape> {
  const arm = scale(direction(s.angle ?? 0), (sign * s.length) / 2);
  const fixed = subtract(center(s), arm);
  return {
    at: add(center(s), arm),
    hint: "Length and angle",
    drag(to, size) {
      const length = Math.max(distance(to, fixed), minimumThickness * size);
      const angle = tidyAngle(angleOf(scale(subtract(to, fixed), sign)));
      const end = add(fixed, scale(direction(angle), sign * length));
      const [x, y] = tidyPoint(middle(fixed, end));
      return { ...s, x, y, length: tidy(length), angle };
    },
  };
}

export const rod: ShapeModule<RodShape> = {
  label: "Rod",
  create([x, y], width, height) {
    const upright = height > width;
    const length = Math.max(width, height);
    return { shape: "rod", x, y, length: tidy(length), thickness: tidy(Math.min(length / 8, width, height)), angle: upright ? 90 : 0 };
  },
  center,
  move(s, by) {
    const [x, y] = tidyPoint(add(center(s), by));
    return { ...s, x, y };
  },
  path: (s) => closedPath(corners(s)),
  outline: corners,
  handles: (s) => [
    endHandle(s, 1),
    endHandle(s, -1),
    {
      at: fromFrame([0, s.thickness / 2], center(s), s.angle ?? 0),
      hint: "Thickness",
      drag: (to, size) => ({ ...s, thickness: tidy(Math.max(2 * Math.abs(toFrame(to, center(s), s.angle ?? 0)[1]), minimumThickness * size)) }),
    },
  ],
  fields: [
    xField(),
    yField(),
    { label: "Length", get: (s) => s.length, set: (s, length) => ({ ...s, length }) },
    { label: "Thickness", get: (s) => s.thickness, set: (s, thickness) => ({ ...s, thickness }) },
    { label: "Angle", unit: "°", get: (s) => s.angle ?? 0, set: (s, angle) => ({ ...s, angle }) },
  ],
};
