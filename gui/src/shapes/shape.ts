// What the GUI has to know about a shape. Every shape is a module of its own; a new shape needs a new
// module and an entry in index.ts, nothing else.
import type { Point, Shape } from "../types.ts";

/** A mark that can be dragged. `size` is the size of the trough or window and serves for smallest measures. */
export interface Handle<S> {
  at: Point;
  hint: string;
  /** Marks that add something, for example a new corner, are drawn smaller. */
  adds?: boolean;
  drag(to: Point, size: number): S;
  /** What a double click does. */
  remove?(): S;
}

/** An input field in the panel. */
export interface Field<S> {
  label: string;
  unit?: string;
  get(shape: S): number;
  set(shape: S, value: number): S;
}

export interface ShapeModule<S extends Shape> {
  label: string;
  /** A shape that fills a box of this size. */
  create(center: Point, width: number, height: number): S;
  center(shape: S): Point;
  move(shape: S, by: Point): S;
  /** Outline for drawing, as an SVG path in the coordinates of the model. */
  path(shape: S): string;
  /** Corners of the outline, curves approximated, counterclockwise. */
  outline(shape: S): Point[];
  handles(shape: S): Handle<S>[];
  fields: Field<S>[];
}

/** Same limits as in the core, relative to the size of the trough or window. */
export const minimumRadius = 1 / 1000;
export const minimumThickness = 1 / 100;

export const closedPath = (points: Point[]): string => "M" + points.map((p) => p.join(" ")).join("L") + "Z";

export const xField = <S extends { x: number }>(): Field<S> => ({ label: "x", get: (s) => s.x, set: (s, x) => ({ ...s, x }) });
export const yField = <S extends { y: number }>(): Field<S> => ({ label: "y", get: (s) => s.y, set: (s, y) => ({ ...s, y }) });
