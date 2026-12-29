import assert from "node:assert/strict";
import { test } from "node:test";
import { changeRole, changeShape, find, handlesOf, insert, isOnEdge, moveItem, remove, rename, replace } from "../src/trough/edit.ts";
import type { Electrode, Model } from "../src/types.ts";
import { example, examples } from "./examples.ts";

const start = example("start");
const withRod: Model = { ...start, electrodes: [...start.electrodes, { id: "rod", role: "supply", voltage: 5, place: "free", shape: "rod", x: 0, y: 0, length: 2, thickness: 0.2, angle: 90 }] };

test("a free electrode jumps to the wall when it touches it, and back", () => {
  assert.deepEqual(find(moveItem(withRod, "rod", [-4.5, 0], 0.1), "rod"), { id: "rod", role: "supply", voltage: 5, place: "free", shape: "rod", x: -4.5, y: 0, length: 2, thickness: 0.2, angle: 90 });
  const onWall = { id: "rod", role: "supply", voltage: 5, place: "edge", side: "left", center: 1, length: 2 };
  assert.deepEqual(find(moveItem(withRod, "rod", [-4.95, 1], 0.1), "rod"), onWall);
  assert.deepEqual(find(moveItem(withRod, "rod", [-20, 1], 0.1), "rod"), onWall);
  assert.deepEqual(moveItem(withRod, "rod", [0, 0], 0.1), withRod);
});

test("a point supply electrode on the wall gets a length", () => {
  const model: Model = { ...start, electrodes: [{ id: "p", role: "supply", voltage: 1, place: "free", shape: "point", x: 0, y: 0 }] };
  assert.deepEqual(find(moveItem(model, "p", [6, 1], 0.1), "p"), { id: "p", role: "supply", voltage: 1, place: "edge", side: "right", center: 1, length: 0.5 });
});

test("a probe stays a point, also on the wall", () => {
  const at = (x: number, y: number) => ({ id: "probe", role: "measure", place: "free", shape: "point", x, y });
  assert.deepEqual(find(moveItem(start, "probe", [2, 1], 0.1), "probe"), at(2, 1));
  assert.deepEqual(find(moveItem(start, "probe", [2, -2.95], 0.1), "probe"), at(2, -3));
  assert.deepEqual(find(moveItem(start, "probe", [9, 1], 0.1), "probe"), at(5, 1));
});

test("obstacles move freely", () => {
  const block = example("block");
  const { id } = block.obstacles[0]!;
  assert.deepEqual(find(moveItem(block, id, [1, -0.5], 0.1), id), { ...block.obstacles[0], x: 1, y: -0.5 });
});

test("new objects get a free place and their own name", () => {
  for (const { model } of examples) {
    for (const kind of ["supply", "measure", "obstacle"] as const) {
      let now = model;
      for (let i = 0; i < 3; ++i) {
        const added = insert(now, kind);
        assert.equal(find(now, added.id), undefined);
        assert.ok(find(added.model, added.id));
        now = added.model;
      }
      assert.equal(now.electrodes.length + now.obstacles.length, model.electrodes.length + model.obstacles.length + 3);
    }
  }
});

test("removing and renaming take care of the reference", () => {
  assert.equal(start.reference, "reference");
  assert.equal("reference" in remove(start, "reference"), false);
  assert.equal(remove(start, "probe").reference, "reference");
  const renamed = rename(start, "reference", "fixed");
  assert.equal(renamed.reference, "fixed");
  assert.ok(find(renamed, "fixed") && !find(renamed, "reference"));
  assert.equal(rename(start, "reference", "probe"), start, "the name is already used");
  assert.equal(rename(start, "reference", ""), start);
});

test("changing the task keeps the place", () => {
  const bottom = find(start, "bottom") as Electrode;
  const measuring = changeRole(bottom, "measure");
  assert.deepEqual(measuring, { id: "bottom", role: "measure", place: "edge", side: "bottom", center: 0, length: "full" });
  assert.deepEqual(changeRole(measuring, "supply"), { ...bottom, voltage: 0 });
});

test("from the wall into the water and back", () => {
  const model: Model = replace(start, "top", { id: "top", role: "supply", voltage: 0, place: "edge", side: "top", center: 1, length: 1 });
  const free = changeShape(model, find(model, "top")!, "circle");
  assert.deepEqual(free, { id: "top", role: "supply", voltage: 0, place: "free", shape: "circle", x: 1, y: 2, radius: 0.5 });
  const back = changeShape(replace(model, "top", free), free, "edge");
  assert.ok(isOnEdge(back));
  assert.deepEqual([back.side, back.center, back.length], ["top", 1, 1]);
});

test("no change leaves old fields behind or alters the old model", () => {
  for (const { model } of examples) {
    const before = structuredClone(model);
    for (const { id } of [...model.electrodes, ...model.obstacles]) {
      for (const handle of handlesOf(model, id)) handle.drag([0.3, 0.2], 10);
      moveItem(model, id, [1, 1], 0.1);
      const item = find(model, id)!;
      const changed = changeShape(model, item, "circle") as object;
      assert.deepEqual(Object.keys(changed).filter((key) => ["points", "width", "angle", "side", "length", "center"].includes(key)), []);
    }
    for (const handle of handlesOf(model, null)) handle.drag([3, 3], 10);
    assert.deepEqual(model, before);
  }
});
