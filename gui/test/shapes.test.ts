import assert from "node:assert/strict";
import { test } from "node:test";
import { boundingBox, direction, distance, isInside, signedArea, subtract } from "../src/geometry.ts";
import { convert, moduleOf, shapes } from "../src/shapes/index.ts";
import type { Handle } from "../src/shapes/shape.ts";
import type { ArcShape, Point, RectangleShape, RodShape, Shape, ShapeName } from "../src/types.ts";

const samples: Shape[] = [
  { shape: "point", x: 1, y: 2 },
  { shape: "circle", x: 1, y: 2, radius: 0.7 },
  { shape: "rod", x: 1, y: 2, length: 3, thickness: 0.4, angle: 30 },
  { shape: "rectangle", x: 1, y: 2, width: 3, height: 1.5, angle: -20 },
  { shape: "arc", x: 1, y: 2, radius: 2, thickness: 0.4, start: 300, end: 60 },
  { shape: "polygon", points: [[0, 0], [2, 0.5], [1, 2]] },
];
const near = (a: Point, b: Point, tolerance = 1e-4) => assert.ok(distance(a, b) < tolerance, `${a} is not ${b}`);
const handle = <S extends Shape>(shape: S, hint: string, number = 0): Handle<S> => moduleOf(shape).handles(shape).filter((h) => h.hint === hint)[number]!;

test("every shape has a sample here", () => assert.deepEqual(samples.map((s) => s.shape).sort(), Object.keys(shapes).sort()));

for (const shape of samples) {
  const module = moduleOf(shape);

  test(`${shape.shape}: moving`, () => {
    const moved = module.move(shape, [0.25, -1.5]);
    near(subtract(module.center(moved), module.center(shape)), [0.25, -1.5]);
    module.outline(moved).forEach((p, i) => near(subtract(p, module.outline(shape)[i]!), [0.25, -1.5]));
    assert.deepEqual(module.move(moved, [-0.25, 1.5]), shape);
  });

  test(`${shape.shape}: a handle that is not moved changes nothing`, () => {
    for (const { at, adds, drag, hint } of module.handles(shape)) {
      if (adds) continue;
      const same = module.outline(drag(at, 10));
      module.outline(shape).forEach((p, i) => assert.ok(distance(p, same[i]!) < 1e-4, hint));
    }
  });

  test(`${shape.shape}: the handle follows the mouse`, () => {
    module.handles(shape).forEach(({ at, adds, drag }, i) => {
      if (adds) return;
      // Along the direction in which the handle can move, so away from or around the center.
      const changed = drag([at[0] + 0.02, at[1] + 0.03], 10), after = module.handles(changed)[i]!.at;
      assert.ok(distance(after, at) > 1e-4 && distance(after, [at[0] + 0.02, at[1] + 0.03]) < 0.04);
    });
  });

  test(`${shape.shape}: fields`, () => {
    for (const { label, get, set } of module.fields) {
      assert.ok(Math.abs(get(set(shape, 1.25)) - 1.25) < 1e-9, label);
      assert.equal(get(set(shape, get(shape))), get(shape));
    }
  });

  test(`${shape.shape}: conversion into every other shape`, () => {
    for (const name of Object.keys(shapes) as ShapeName[]) {
      const converted = convert(shape, name, 0.5);
      assert.equal(converted.shape, name);
      assert.doesNotMatch(moduleOf(converted).path(converted), /NaN|Infinity/);
      const { center } = boundingBox(module.outline(shape));
      if (shape.shape !== "arc" && name !== "arc") near(boundingBox(moduleOf(converted).outline(converted)).center, center, 0.02);
      if (name !== "point") assert.ok(signedArea(moduleOf(converted).outline(converted)) > 0, name);
    }
  });
}

test("the end of a rod turns it around the other end", () => {
  const rod: RodShape = { shape: "rod", x: 0, y: 0, length: 2, thickness: 0.2, angle: 0 };
  const turned = handle(rod, "Length and angle").drag([-1, 3], 10);
  assert.deepEqual(turned, { ...rod, x: -1, y: 1.5, length: 3, angle: 90 });
  const other = handle(rod, "Length and angle", 1).drag([1, -3], 10);
  assert.deepEqual(other, { ...rod, x: 1, y: -1.5, length: 3, angle: 90 });
});

test("the corner of a turned rectangle leaves the opposite one in place", () => {
  const shape: RectangleShape = { shape: "rectangle", x: 1, y: 1, width: 2, height: 1, angle: 40 };
  const before = shapes.rectangle.outline(shape), after = shapes.rectangle.outline(handle(shape, "Width and height", 2).drag([3, 4], 10));
  near(after[0]!, before[0]!);
  near(after[2]!, [3, 4]);
});

test("shapes do not become smaller than the program allows", () => {
  const center: Point = [1, 2];
  for (const shape of samples) {
    if (shape.shape === "polygon") continue;
    for (const { drag } of moduleOf(shape).handles(shape)) {
      const small = drag(center, 10) as unknown as Record<string, number>;
      for (const [name, least] of [["radius", 0.01], ["length", 0.1], ["thickness", 0.1], ["width", 0.1], ["height", 0.1]] as const) {
        if (name in small) assert.ok(small[name]! >= least, `${shape.shape} ${name} ${small[name]}`);
      }
    }
  }
});

test("an arc goes counterclockwise from start to end", () => {
  const arc: ArcShape = { shape: "arc", x: 0, y: 0, radius: 2, thickness: 0.5, start: 300, end: 60 };
  const outline = shapes.arc.outline(arc);
  assert.ok(isInside(outline, [2, 0]) && !isInside(outline, [-2, 0]) && !isInside(outline, [0, 0]));
  near(handle(arc, "Radius").at, [2, 0]);
  near(handle(arc, "Start").at, [2 * direction(300)[0], 2 * direction(300)[1]]);
});

test("corners of a free shape", () => {
  const shape = samples[5] as Extract<Shape, { shape: "polygon" }>;
  const added = handle(shape, "Drag to add a corner").drag([1, -1], 10);
  assert.deepEqual(added.points, [[0, 0], [1, -1], [2, 0.5], [1, 2]]);
  assert.equal(handle(shape, "Corner").remove, undefined, "a triangle keeps its corners");
  assert.deepEqual(handle(added, "Corner. Double-click to remove it", 1).remove!().points, shape.points);
});
