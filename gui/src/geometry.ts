// Small helpers for points in the plane. Angles are in degrees, counterclockwise.
import type { Point } from "./types.ts";

export const add = (a: Point, b: Point): Point => [a[0] + b[0], a[1] + b[1]];
export const subtract = (a: Point, b: Point): Point => [a[0] - b[0], a[1] - b[1]];
export const scale = (a: Point, factor: number): Point => [a[0] * factor, a[1] * factor];
export const middle = (a: Point, b: Point): Point => [(a[0] + b[0]) / 2, (a[1] + b[1]) / 2];
export const dot = (a: Point, b: Point): number => a[0] * b[0] + a[1] * b[1];
export const cross = (a: Point, b: Point): number => a[0] * b[1] - a[1] * b[0];
export const distance = (a: Point, b: Point): number => Math.hypot(a[0] - b[0], a[1] - b[1]);
export const clamp = (value: number, low: number, high: number): number => Math.max(low, Math.min(high, value));

export const direction = (angle: number): Point => [Math.cos((angle * Math.PI) / 180), Math.sin((angle * Math.PI) / 180)];
export const angleOf = (a: Point): number => (Math.atan2(a[1], a[0]) * 180) / Math.PI;
/** The same direction between 0 and 360 degrees. */
export const positiveAngle = (angle: number): number => ((angle % 360) + 360) % 360;

/** `local` is given in a frame that is moved to `origin` and turned by `angle`. */
export function fromFrame(local: Point, origin: Point, angle: number): Point {
  const [c, s] = direction(angle);
  return [origin[0] + c * local[0] - s * local[1], origin[1] + s * local[0] + c * local[1]];
}
export function toFrame(point: Point, origin: Point, angle: number): Point {
  const [c, s] = direction(angle);
  const [x, y] = subtract(point, origin);
  return [c * x + s * y, -s * x + c * y];
}

/** Part of the way from a to b where the line comes closest to p, between 0 and 1. */
export function closestPart(p: Point, a: Point, b: Point): number {
  const along = subtract(b, a);
  return clamp(dot(subtract(p, a), along) / (dot(along, along) || 1), 0, 1);
}
export const between = (a: Point, b: Point, part: number): Point => add(a, scale(subtract(b, a), part));

export function isInside(points: Point[], [x, y]: Point): boolean {
  let inside = false;
  points.forEach(([ax, ay], i) => {
    const [bx, by] = points[(i + 1) % points.length]!;
    if (ay > y !== by > y && x < ax + ((y - ay) / (by - ay)) * (bx - ax)) inside = !inside;
  });
  return inside;
}

export interface Box { center: Point; width: number; height: number }

export function boundingBox(points: Point[]): Box {
  const xs = points.map((p) => p[0]), ys = points.map((p) => p[1]);
  const low: Point = [Math.min(...xs), Math.min(...ys)], high: Point = [Math.max(...xs), Math.max(...ys)];
  return { center: middle(low, high), width: high[0] - low[0], height: high[1] - low[1] };
}

/** The longer side of the box around the points */
export function longerSide(points: Point[]): number {
  const { width, height } = boundingBox(points);
  return Math.max(width, height);
}

export const signedArea = (points: Point[]): number =>
  points.reduce((sum, p, i) => sum + cross(p, points[(i + 1) % points.length]!) / 2, 0);

/** Six digits, so that dragging does not leave numbers like 2.4000000000000004 in the model. */
export const tidy = (value: number): number => Number(value.toPrecision(6)) + 0;
export const tidyPoint = (p: Point): Point => [tidy(p[0]), tidy(p[1])];
export const tidyAngle = (angle: number): number => Math.round(angle * 10) / 10 + 0;
