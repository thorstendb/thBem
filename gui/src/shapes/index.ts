// All shapes. The rest of the GUI works with shapes only through this file.
import { boundingBox, tidyPoint } from "../geometry.ts";
import type { Shape, ShapeName } from "../types.ts";
import { arc } from "./arc.ts";
import { circle } from "./circle.ts";
import { point } from "./point.ts";
import { polygon } from "./polygon.ts";
import { rectangle } from "./rectangle.ts";
import { rod } from "./rod.ts";
import type { ShapeModule } from "./shape.ts";

export const shapes = { point, circle, rod, rectangle, arc, polygon };

export const moduleOf = <S extends Shape>(shape: S): ShapeModule<S> => shapes[shape.shape] as unknown as ShapeModule<S>;

/** The same place and about the same size in another shape. Points get the size `pointSize`. */
export function convert(shape: Shape, name: ShapeName, pointSize: number): Shape {
  if (shape.shape === name) return shape;
  const outline = moduleOf(shape).outline(shape);
  if (name === "polygon" && shape.shape !== "point") return { shape: "polygon", points: outline.map(tidyPoint) };
  const box = boundingBox(outline);
  const center = shape.shape === "polygon" ? tidyPoint(box.center) : moduleOf(shape).center(shape);
  return shapes[name].create(center, box.width || pointSize, box.height || pointSize);
}
