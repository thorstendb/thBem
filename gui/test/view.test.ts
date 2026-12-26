import assert from "node:assert/strict";
import { test } from "node:test";
import { distance } from "../src/geometry.ts";
import type { Point } from "../src/types.ts";
import { View } from "../src/view.ts";

const near = (a: Point, b: Point) => assert.ok(distance(a, b) < 1e-9, `${a} is not ${b}`);
const view = new View();
view.resize(800, 600);
view.fit({ center: [1, 2], width: 10, height: 5 }, 50);

test("the trough fits with a border", () => {
  near(view.toScreen([-4, 2]), [50, 300]);
  near(view.toScreen([6, 4.5]), [750, 125]);
  assert.equal(view.toLength(70), 1);
  assert.equal(view.transform, "matrix(70 0 0 -70 330 440)");
});

test("both directions belong together", () => near(view.toModel(view.toScreen([0.3, -7])), [0.3, -7]));

test("drag coordinates have no more digits than pixels", () => assert.deepEqual(view.round([1.23456, -0.001]), [1.23, -0]));

test("zoom keeps the point under the mouse, pan moves everything", () => {
  const under = view.toModel([100, 200]);
  view.zoom([100, 200], 2.5);
  near(view.toScreen(under), [100, 200]);
  view.pan([10, -20]);
  near(view.toScreen(under), [110, 180]);
});
