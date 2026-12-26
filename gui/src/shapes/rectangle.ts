import { add, angleOf, fromFrame, middle, subtract, tidy, tidyAngle, tidyPoint, toFrame } from "../geometry.ts";
import type { Point, RectangleShape } from "../types.ts";
import { closedPath, type Handle, minimumThickness, type ShapeModule, xField, yField } from "./shape.ts";

const center = (s: RectangleShape): Point => [s.x, s.y];
const signs: Point[] = [[-1, -1], [1, -1], [1, 1], [-1, 1]];
const corner = (s: RectangleShape, [a, b]: Point): Point => fromFrame([(a * s.width) / 2, (b * s.height) / 2], center(s), s.angle ?? 0);

/** Dragging a corner leaves the opposite one where it is. */
function cornerHandle(s: RectangleShape, sign: Point): Handle<RectangleShape> {
  const angle = s.angle ?? 0;
  const fixed = corner(s, [-sign[0], -sign[1]]);
  return {
    at: corner(s, sign),
    hint: "Width and height",
    drag(to, size) {
      const local = toFrame(to, fixed, angle);
      const width = tidy(Math.max(local[0] * sign[0], minimumThickness * size));
      const height = tidy(Math.max(local[1] * sign[1], minimumThickness * size));
      const [x, y] = tidyPoint(middle(fixed, fromFrame([width * sign[0], height * sign[1]], fixed, angle)));
      return { ...s, x, y, width, height };
    },
  };
}

export const rectangle: ShapeModule<RectangleShape> = {
  label: "Rectangle",
  create: ([x, y], width, height) => ({ shape: "rectangle", x, y, width: tidy(width), height: tidy(height), angle: 0 }),
  center,
  move(s, by) {
    const [x, y] = tidyPoint(add(center(s), by));
    return { ...s, x, y };
  },
  path: (s) => closedPath(signs.map((sign) => corner(s, sign))),
  outline: (s) => signs.map((sign) => corner(s, sign)),
  handles: (s) => [
    ...signs.map((sign) => cornerHandle(s, sign)),
    { at: corner(s, [1, 0]), hint: "Angle", drag: (to) => ({ ...s, angle: tidyAngle(angleOf(subtract(to, center(s)))) }) },
  ],
  fields: [
    xField(),
    yField(),
    { label: "Width", get: (s) => s.width, set: (s, width) => ({ ...s, width }) },
    { label: "Height", get: (s) => s.height, set: (s, height) => ({ ...s, height }) },
    { label: "Angle", unit: "°", get: (s) => s.angle ?? 0, set: (s, angle) => ({ ...s, angle }) },
  ],
};
