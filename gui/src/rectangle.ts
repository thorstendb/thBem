// The rectangle that borders the drawing: the trough or the window of the magnetic field.
import { middle, subtract, tidy } from "./geometry.ts";
import type { Handle } from "./shapes/shape.ts";
import type { Point } from "./types.ts";

export interface Rectangle { width: number; height: number; x?: number; y?: number }

const centerOf = ({ x = 0, y = 0 }: Rectangle): Point => [x, y];

/** Counterclockwise, starting at the bottom left */
export function rectangleCorners(rectangle: Rectangle): Point[] {
  const [x, y] = centerOf(rectangle), a = rectangle.width / 2, b = rectangle.height / 2;
  return [[x - a, y - b], [x + a, y - b], [x + a, y + b], [x - a, y + b]];
}

/** The middle stays where it is, so that the coordinates of everything else keep their meaning. */
export function rectangleHandles<M>(rectangle: Rectangle, apply: (size: { width: number; height: number }) => M): Handle<M>[] {
  const all = rectangleCorners(rectangle);
  const smallest = Math.max(rectangle.width, rectangle.height) / 50;
  const resize = (to: Point, horizontal: boolean, vertical: boolean) => {
    const [x, y] = subtract(to, centerOf(rectangle));
    const width = horizontal ? tidy(Math.max(2 * Math.abs(x), smallest)) : rectangle.width;
    const height = vertical ? tidy(Math.max(2 * Math.abs(y), smallest)) : rectangle.height;
    return apply({ width, height });
  };
  return [
    ...all.map((at): Handle<M> => ({ at, hint: "Width and height", drag: (to) => resize(to, true, true) })),
    ...all.map((at, i): Handle<M> => ({
      at: middle(at, all[(i + 1) % 4]!),
      hint: i % 2 ? "Width" : "Height",
      drag: (to) => resize(to, i % 2 === 1, i % 2 === 0),
    })),
  ];
}
