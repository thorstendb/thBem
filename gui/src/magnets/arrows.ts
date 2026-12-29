// Where arrowheads are put on field lines and letters on magnets. Arrowheads have the same size at every
// zoom, so they are drawn in pixels.
import { add, between, cross, distance, dot, middle, scale, subtract } from "../geometry.ts";
import type { Path, Point } from "../types.ts";

const samples = 8;  // points per Bézier curve that measure its length

function pointOn([a, b, c, d]: [Point, Point, Point, Point], t: number): Point {
  const s = 1 - t;
  const weights = [s * s * s, 3 * s * s * t, 3 * s * t * t, t * t * t];
  return [a, b, c, d].reduce<Point>((sum, p, i) => add(sum, scale(p, weights[i]!)), [0, 0]);
}

/** Points along the path and the length up to each of them */
export function measure(path: Path): { points: Point[]; lengths: number[] } {
  const points: Point[] = [path[0]!], lengths = [0];
  for (let i = 0; i + 3 < path.length; i += 3) {
    const part = path.slice(i, i + 4) as [Point, Point, Point, Point];
    for (let k = 1; k <= samples; ++k) {
      const next = pointOn(part, k / samples);
      lengths.push(lengths.at(-1)! + distance(points.at(-1)!, next));
      points.push(next);
    }
  }
  return { points, lengths };
}
export type Measured = ReturnType<typeof measure>;

export interface Arrow { at: Point; along: Point }

/** Where the arrows of a line are and in which direction they point: evenly spread, about `spacing` apart. */
export function arrowsOn({ points, lengths }: Measured, spacing: number): Arrow[] {
  const total = lengths.at(-1)!;
  const count = Math.round(total / spacing);
  return Array.from({ length: count }, (_, i) => {
    const wanted = (total * (i + 0.5)) / count;
    const next = Math.max(1, lengths.findIndex((length) => length >= wanted));
    const from = points[next - 1]!, to = points[next]!, step = distance(from, to) || 1;
    const along = scale(subtract(to, from), 1 / step);
    return { at: add(from, scale(along, wanted - lengths[next - 1]!)), along };
  });
}

/** Leaves out arrows that are too close to another one. Where lines are dense, their neighbors show the direction. */
export function thinOut(arrows: Arrow[], least: number): Arrow[] {
  const kept: Arrow[] = [];
  for (const arrow of arrows) if (kept.every(({ at }) => distance(at, arrow.at) >= least)) kept.push(arrow);
  return kept;
}

/** An SVG path for a triangle that points along `along`, both in pixels */
export function arrowhead([x, y]: Point, [a, b]: Point, size: number): string {
  const corner = (forward: number, aside: number) => `${(x + size * (forward * a - aside * b)).toFixed(1)} ${(y + size * (forward * b + aside * a)).toFixed(1)}`;
  return `M${corner(0.6, 0)}L${corner(-0.4, 0.4)}L${corner(-0.4, -0.4)}Z`;
}

/**
 * A line through `at` at right angles to `along` cuts the outline. The middle of the longest piece inside,
 * so that a letter there does not lie next to the body.
 */
export function middleAcross(outline: Point[], at: Point, along: Point): Point {
  const cuts = outline.flatMap((a, i): Point[] => {
    const b = outline[(i + 1) % outline.length]!;
    const [from, to] = [dot(subtract(a, at), along), dot(subtract(b, at), along)];
    return from < 0 !== to < 0 ? [between(a, b, from / (from - to))] : [];
  }).sort((a, b) => cross(along, subtract(a, b)));
  let best = { length: 0, at };
  for (let i = 0; i + 1 < cuts.length; i += 2) {
    const length = distance(cuts[i]!, cuts[i + 1]!);
    if (length > best.length) best = { length, at: middle(cuts[i]!, cuts[i + 1]!) };
  }
  return best.at;
}
