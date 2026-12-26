import { add, tidyPoint } from "../geometry.ts";
import type { PointShape } from "../types.ts";
import { type ShapeModule, xField, yField } from "./shape.ts";

/** Points have no size. They are drawn as a mark that looks the same at every zoom, see drawing.ts. */
export const point: ShapeModule<PointShape> = {
  label: "Point",
  create: ([x, y]) => ({ shape: "point", x, y }),
  center: (s) => [s.x, s.y],
  move(s, by) {
    const [x, y] = tidyPoint(add([s.x, s.y], by));
    return { ...s, x, y };
  },
  path: () => "",
  outline: (s) => [[s.x, s.y]],
  handles: () => [],
  fields: [xField(), yField()],
};
