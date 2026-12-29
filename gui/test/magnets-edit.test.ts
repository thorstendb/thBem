import assert from "node:assert/strict";
import { test } from "node:test";
import { distance } from "../src/geometry.ts";
import { changeShape, find, handlesOf, insert, type Item, moveItem, plainAngle, polesOf, remove, rename, replace, shapeOf, windowFields } from "../src/magnets/edit.ts";
import { shapes } from "../src/shapes/index.ts";
import type { Magnet, MagnetModel, Point, ShapeName } from "../src/types.ts";
import { magnetExample, magnetExamples } from "./examples.ts";

const start = magnetExample("start");
const wire = { id: "wire1", x: 6, y: 2, radius: 0.3, current: 500 };
const full: MagnetModel = { ...start, wires: [wire] };
const itemsOf = (model: MagnetModel): Item[] => [...model.magnets, ...model.obstacles, ...model.wires, ...model.probes];

test("every kind of object is found, moved, renamed and removed", () => {
  for (const id of ["magnet1", "iron1", "wire1", "probe1"]) {
    const item = find(full, id) as Item & { x: number; y: number };
    assert.deepEqual(find(moveItem(full, id, [0.5, -1]), id), { ...item, x: item.x + 0.5, y: item.y - 1 });
    assert.deepEqual(find(rename(full, id, "other"), "other"), { ...item, id: "other" });
    assert.equal(find(remove(full, id), id), undefined);
    assert.equal(itemsOf(remove(full, id)).length, 3);
  }
  assert.equal(rename(full, "wire1", "probe1"), full, "the name is already used");
});

test("probes stay in the window", () => {
  assert.deepEqual(find(moveItem(full, "probe1", [30, -30]), "probe1"), { id: "probe1", x: 10, y: -6 });
  assert.deepEqual(find(moveItem(full, "wire1", [30, 0]), "wire1"), { ...wire, x: 36 }, "other objects show an error there");
});

test("new objects get a free place and their own name", () => {
  for (const { model } of magnetExamples) {
    let now = model;
    for (const kind of ["magnet", "iron", "wire", "probe", "magnet"] as const) {
      const added = insert(now, kind);
      assert.equal(find(now, added.id), undefined);
      assert.ok(find(added.model, added.id));
      now = added.model;
    }
    assert.equal(itemsOf(now).length, itemsOf(model).length + 5);
  }
});

test("another shape keeps the poles where they are", () => {
  const magnet: Magnet = { id: "m", shape: "rectangle", x: 1, y: 2, width: 3, height: 1, angle: 30, remanence: -0.5, direction: 170 };
  const model: MagnetModel = { ...start, magnets: [magnet] };
  assert.equal(polesOf(magnet), -160);
  for (const name of ["circle", "polygon", "rod", "rectangle"] as const) {
    const changed = changeShape(model, magnet, name) as Magnet;
    assert.deepEqual([changed.shape, polesOf(changed), changed.remanence], [name, -160, -0.5]);
  }
  const arc = changeShape(model, magnet, "arc") as Magnet;
  assert.ok(arc.shape === "arc" && !("direction" in arc), "it is magnetized along the arc");
  assert.equal(polesOf(arc), 180);
  assert.equal(polesOf(changeShape(model, arc, "circle") as Magnet), 180);
  assert.equal(changeShape(model, magnet, "point"), magnet);
});

test("only shapes without an angle have a mark for the direction", () => {
  const model = (name: ShapeName) => replace(start, "magnet1", changeShape(start, find(start, "magnet1")!, name));
  for (const name of ["circle", "polygon", "rod", "rectangle", "arc"] as const) {
    const marks = handlesOf(model(name), "magnet1").filter((h) => h.hint === "Direction");
    assert.equal(marks.length, name === "circle" || name === "polygon" ? 1 : 0, name);
    for (const { drag, at } of marks) {
      assert.ok(at[0] > -4, "it lies on the side of N");
      const turned = find(drag([-4, 5], 20), "magnet1") as Magnet;
      assert.equal(polesOf(turned), 90);
      assert.deepEqual(shapeOf(turned), shapeOf(find(model(name), "magnet1") as Magnet));
    }
  }
});

test("a turned magnet takes its poles along", () => {
  const angle = handlesOf(start, "magnet1").find((h) => h.hint === "Angle")!;
  const turned = find(angle.drag([-4, 3], 20), "magnet1") as Magnet;
  assert.deepEqual([turned.direction, polesOf(turned)], [0, 90]);
});

test("the size of the window changes on both sides", () => {
  const model: MagnetModel = { ...start, window: { width: 10, height: 6, x: 3, y: 1 } };
  const width = handlesOf(model, null).find((h) => h.hint === "Width")!;
  assert.deepEqual(width.at, [8, 1]);
  assert.deepEqual(width.drag([9, 0], 10).window, { width: 12, height: 6, x: 3, y: 1 });
  const [, height] = windowFields;
  assert.deepEqual(height!.set(model, 4).window, { width: 10, height: 4, x: 3, y: 1 });
  assert.equal(height!.set(model, 0), model);
});

test("handles of wires and iron", () => {
  const [radius] = handlesOf(full, "wire1");
  assert.deepEqual(find(radius!.drag([6.5, 2], 20), "wire1"), { ...wire, radius: 0.5 });
  const corner = handlesOf(full, "iron1")[2]!;
  assert.deepEqual(find(corner.drag([4, 4], 20), "iron1"), { ...find(full, "iron1"), x: 3.125, y: 0.25, width: 1.75, height: 7.5 });
});

test("no change leaves old fields behind or alters the old model", () => {
  for (const { model } of magnetExamples) {
    const before = structuredClone(model);
    for (const { id } of itemsOf(model)) {
      for (const handle of handlesOf(model, id)) handle.drag([0.3, 0.2], 10);
      moveItem(model, id, [1, 1]);
      for (const name of Object.keys(shapes) as ShapeName[]) {
        const changed = changeShape(model, find(model, id)!, name) as object;
        if (name === "circle") assert.deepEqual(Object.keys(changed).filter((key) => ["points", "width", "angle", "start", "length"].includes(key)), []);
      }
    }
    for (const handle of handlesOf(model, null)) handle.drag([3, 3], 10);
    assert.deepEqual(model, before);
  }
});

test("angles between -180 and 180 degrees", () => {
  assert.deepEqual([0, 180, -180, 190, 540, -90, 720.04].map(plainAngle), [0, 180, 180, -170, 180, -90, 0]);
  assert.ok(!Object.is(plainAngle(-360), -0));
});

test("handles are apart from each other", () => {
  for (const name of ["circle", "polygon"] as const) {
    const model = replace(start, "magnet1", changeShape(start, find(start, "magnet1")!, name));
    const [poles, ...others] = handlesOf(model, "magnet1").map((h): Point => h.at);
    for (const other of others) assert.ok(distance(poles!, other) > 0.5);
  }
});
