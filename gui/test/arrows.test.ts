import assert from "node:assert/strict";
import { test } from "node:test";
import { distance } from "../src/geometry.ts";
import { arrowhead, arrowsOn, measure, middleAcross, thinOut } from "../src/magnets/arrows.ts";
import { formatDirection, formatField } from "../src/magnets/drawing.ts";
import { formatAccuracy } from "../src/tab.ts";
import type { Path, Point } from "../src/types.ts";

const near = (a: Point, b: Point, tolerance = 1e-9) => assert.ok(distance(a, b) < tolerance, `${a} is not ${b}`);
/** Two straight pieces of 6 and 3 around a corner */
const corner: Path = [[0, 0], [2, 0], [4, 0], [6, 0], [6, 1], [6, 2], [6, 3]];
const k = (4 / 3) * (Math.SQRT2 - 1);
const quarter: Path = [[1, 0], [1, k], [k, 1], [0, 1]];

test("length of a path", () => {
  assert.ok(Math.abs(measure(corner).lengths.at(-1)! - 9) < 1e-12);
  assert.ok(Math.abs(measure(quarter).lengths.at(-1)! - Math.PI / 2) < 0.005);
});

test("arrows are evenly spread and point along the line", () => {
  const arrows = arrowsOn(measure(corner), 3);
  assert.equal(arrows.length, 3);
  near(arrows[0]!.at, [1.5, 0]);
  near(arrows[0]!.along, [1, 0]);
  near(arrows[1]!.at, [4.5, 0]);
  near(arrows[2]!.at, [6, 1.5]);
  near(arrows[2]!.along, [0, 1]);
  const [half] = arrowsOn(measure(quarter), 1.5);
  near(half!.at, [Math.SQRT1_2, Math.SQRT1_2], 0.01);
  near(half!.along, [-Math.SQRT1_2, Math.SQRT1_2], 0.15);
});

test("short lines have no arrows", () => assert.deepEqual(arrowsOn(measure(corner), 20), []));

test("arrows keep their distance", () => {
  const at = (x: number) => ({ at: [x, 0] as Point, along: [1, 0] as Point });
  assert.deepEqual(thinOut([0, 1, 5, 6.5, 2, 9].map(at), 2), [0, 5, 2, 9].map(at));
});

test("the tip points forward", () => assert.equal(arrowhead([10, 20], [0, 1], 10), "M10.0 26.0L6.0 16.0L14.0 16.0Z"));

test("letters lie in the widest part of a magnet", () => {
  const triangle: Point[] = [[0, 0], [4, 0], [0, 4]];
  near(middleAcross(triangle, [1, 7], [2, 0]), [1, 1.5]);
  near(middleAcross(triangle, [9, 1], [0, -1]), [1.5, 1]);
  const hook: Point[] = [[0, 0], [5, 0], [5, 3], [3, 3], [3, 1], [1, 1], [1, 3], [0, 3]];
  near(middleAcross(hook, [2, 2], [0, 1]), [4, 2]);
  near(middleAcross(hook, [2, 2], [0, -1]), [4, 2]);
  near(middleAcross(triangle, [9, 9], [1, 0]), [9, 9]);
});

test("numbers as they are shown", () => {
  assert.deepEqual([258.836, 6.16517, 0.01234, 1204.7, 0, undefined].map(formatField), ["258.8 mT", "6.165 mT", "0.012 mT", "1205 mT", "0 mT", "– mT"]);
  assert.deepEqual([90.04, -179.99, -12.34, -0.01, null, undefined].map(formatDirection), ["90.0°", "180.0°", "−12.3°", "0.0°", "–", "–"]);
  assert.deepEqual([1.4e-7, 2.6e-12, 0.31, 2, 40].map(formatAccuracy), ["1 · 10⁻⁷", "3 · 10⁻¹²", "3 · 10⁻¹", "2", "4 · 10¹"]);
});
