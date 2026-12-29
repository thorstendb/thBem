import assert from "node:assert/strict";
import { test } from "node:test";
import { closestPart, distance, middle, scale, subtract } from "../src/geometry.ts";
import { convertTrough, corners, edgeHandles, endsOf, moveOnEdge, reshape, sides, troughFields, troughHandles } from "../src/trough/trough.ts";
import type { EdgePlace, Electrode, Model, Point, Trough } from "../src/types.ts";
import { example } from "./examples.ts";

const near = (a: Point, b: Point, tolerance = 1e-5) => assert.ok(distance(a, b) < tolerance, `${a} is not ${b}`);
const strip = (id: string, side: EdgePlace["side"], center: number, length: number | "full"): Electrode => ({ id, role: "supply", voltage: 0, place: "edge", side, center, length });
const withStrips = (trough: Trough, ...electrodes: Electrode[]): Model => ({ version: 1, trough, electrodes, obstacles: [] });
const rectangle: Trough = { shape: "rectangle", width: 10, height: 6 };
const place = (model: Model, i: number) => model.electrodes[i] as Electrode & EdgePlace;
const middleOf = (model: Model, i: number): Point => middle(...endsOf(model.trough, place(model, i))!);

test("center counts to the right and upwards", () => {
  const model = withStrips(rectangle, strip("a", "bottom", 1, 2), strip("b", "right", 1, 2), strip("c", "top", 1, 2), strip("d", "left", 1, 2), strip("e", "top", 0, "full"));
  assert.deepEqual([0, 1, 2, 3, 4].map((i) => middleOf(model, i)), [[1, -3], [5, 1], [1, 3], [-5, 1], [0, 3]]);
  assert.deepEqual(endsOf(rectangle, place(model, 4)), [[5, 3], [-5, 3]]);
});

test("an electrode moves along its side, stops at the corner and jumps to the next side", () => {
  const start: EdgePlace = { place: "edge", side: "bottom", center: 0, length: 2 };
  assert.deepEqual(moveOnEdge(rectangle, start, [1.5, 0.5]), { ...start, center: 1.5 });
  assert.deepEqual(moveOnEdge(rectangle, start, [4.8, 0.1]), { ...start, center: 4 });
  assert.deepEqual(moveOnEdge(rectangle, start, [4.8, 2]), { ...start, side: "right", center: -1 });
  assert.deepEqual(moveOnEdge(rectangle, { ...start, length: "full" }, [0.5, 5]), { ...start, side: "top", length: "full" });
});

test("an electrode that is too long for the next side becomes shorter", () => {
  assert.deepEqual(moveOnEdge(rectangle, { place: "edge", side: "bottom", center: 0, length: 8 }, [4.9, 3]), { place: "edge", side: "right", center: 0, length: 6 });
});

test("the ends of an electrode", () => {
  for (const side of ["bottom", "right", "top", "left"] as const) {
    const old: EdgePlace = { place: "edge", side, center: 0.5, length: 2 };
    const before = endsOf(rectangle, old)!;
    edgeHandles(rectangle, old).forEach((handle, i) => {
      near(handle.at, before[i]!);
      const target = subtract(before[i]!, scale(subtract(before[1 - i]!, before[i]!), 0.25));
      const after = endsOf(rectangle, handle.drag(target, 10))!;
      near(after[i]!, target);
      near(after[1 - i]!, before[1 - i]!);
    });
  }
});

test("the size of a rectangle changes on both sides, electrodes stay where they fit", () => {
  const model = withStrips(rectangle, strip("a", "bottom", 1, 2), strip("b", "top", 0, 9), strip("c", "left", 0, "full"));
  const width = troughHandles(model).filter((h) => h.hint === "Width")[0]!;
  near(width.at, [5, 0]);
  const smaller = width.drag([3, 1], 10);
  assert.deepEqual(smaller.trough, { ...rectangle, width: 6 });
  assert.deepEqual(smaller.electrodes, [strip("a", "bottom", 1, 2), strip("b", "top", 0, 6), strip("c", "left", 0, "full")]);
  assert.deepEqual(troughFields(model)[1]!.set(model, 8).trough, { ...rectangle, height: 8 });
});

test("a rectangle becomes a free shape and back without moving anything", () => {
  const model = withStrips({ ...rectangle, x: 1, y: -2 }, strip("a", "bottom", 1, 2), strip("b", "right", 1, 2), strip("c", "top", 1, 2), strip("d", "left", 1, 2), strip("e", "top", 0, "full"));
  const free = convertTrough(model, "polygon");
  assert.deepEqual(free.electrodes.map((e) => (e as EdgePlace).side), [1, 2, 3, 4, 3]);
  model.electrodes.forEach((_, i) => near(middleOf(free, i), middleOf(model, i)));
  assert.deepEqual(convertTrough(free, "rectangle"), model);
});

test("adding a corner keeps every electrode at its place", () => {
  const free = convertTrough(withStrips(rectangle, strip("a", "bottom", -2.5, 2), strip("b", "bottom", 3, 1), strip("c", "left", 1, 2), strip("d", "right", 1, 2)), "polygon");
  const handles = troughHandles(free).filter((h) => h.adds);
  assert.equal(handles.length, 4);
  handles.forEach((handle, i) => {
    const changed = handle.drag(handle.at, 10);
    assert.equal(corners(changed.trough).length, 5);
    near(corners(changed.trough)[i + 1]!, handle.at);
    free.electrodes.forEach((_, e) => near(middleOf(changed, e), middleOf(free, e)));
  });
  const split = handles[0]!.drag([0, -5], 10);
  assert.deepEqual(split.electrodes.map((e) => (e as EdgePlace).side), [1, 2, 5, 3]);
});

test("removing a corner moves only the electrodes next to it", () => {
  const model = example("hexagon");
  const strips = { ...model, obstacles: [], electrodes: [1, 2, 3, 4, 5, 6].map((side) => strip(String(side), side, 0.3, 1)) };
  const old = sides(model.trough);
  troughHandles(strips).filter((h) => h.remove).forEach((handle, corner) => {
    const changed = handle.remove!();
    const now = sides(changed.trough);
    assert.equal(now.length, 5);
    old.forEach(({ number }, i) => {
      const center = middleOf(changed, i), before = middleOf(strips, i);
      const beside = number === corner + 1 || number === (corner + 5) % 6 + 1;
      if (!beside) return near(center, before);
      const merged = now.find((side) => distance(side.from, old[(corner + 5) % 6]!.from) < 1e-9)!;
      assert.equal(place(changed, i).side, merged.number);
      assert.ok(closestPart(center, merged.from, merged.to) > 0);
    });
  });
});

test("moving a corner keeps the distance from the middle of the side", () => {
  const free = convertTrough(withStrips(rectangle, strip("a", "bottom", 1, 2), strip("b", "top", 0, "full")), "polygon");
  const moved = troughHandles(free)[1]!.drag([7, -3], 10);
  assert.deepEqual([place(moved, 0).center, place(moved, 0).length, place(moved, 1).length], [1, 2, "full"]);
  assert.equal(reshape(free, free.trough).electrodes.length, 2);
});

test("points on the wall stay on it, others stay where they are", () => {
  const start = example("start");
  const at = (model: Model, id: string): Point => { const e = model.electrodes.find((one) => one.id === id) as Electrode & { x: number; y: number }; return [e.x, e.y]; };
  const higher = reshape(start, { shape: "rectangle", width: 10, height: 8 });
  assert.deepEqual([at(higher, "reference"), at(higher, "probe")], [[0, 4], [0, 0]]);
  const slanted = troughHandles(convertTrough(start, "polygon"))[3]!.drag([-3, 2], 10);
  near(at(slanted, "reference"), [1, 2.5]);
  assert.deepEqual(at(slanted, "probe"), [0, 0]);
});
