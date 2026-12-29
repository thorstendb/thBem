import assert from "node:assert/strict";
import { test } from "node:test";
import { remove, troughKind } from "../src/trough/edit.ts";
import { type Answer as AnyAnswer, Editor } from "../src/editor.ts";
import type { Model, Result } from "../src/types.ts";
import { example } from "./examples.ts";

type Answer = AnyAnswer<Result>;
const start = example("start");
const sized = (width: number): Model => ({ ...start, trough: { shape: "rectangle", width, height: 6 } });
const widthOf = (model: Model) => (model.trough.shape === "rectangle" ? model.trough.width : 0);
const result = (mean: number): Answer => ({ result: { version: 1, equipotentials: [], fieldLines: [], electrodes: [], accuracy: { mean, max: 0 } } satisfies Result });
const settle = () => new Promise((resolve) => setImmediate(resolve));

test("undo and redo, one step for one drag", async () => {
  const editor = new Editor<Model, Result>(troughKind, sized(1), async () => result(0), () => {});
  const drag = {}, next = {};
  for (const width of [2, 3, 4]) editor.change(sized(width), drag);
  for (const width of [5, 6]) editor.change(sized(width), next);
  editor.change(sized(7));
  editor.change(sized(8));
  const seen: number[] = [];
  while (editor.canUndo) { editor.undo(); seen.push(widthOf(editor.model)); }
  assert.deepEqual(seen, [7, 6, 4, 1]);
  editor.undo();
  editor.redo();
  editor.redo();
  assert.equal(widthOf(editor.model), 6);
  editor.change(sized(9), next);
  assert.equal(editor.canRedo, false);
  editor.undo();
  assert.equal(widthOf(editor.model), 6, "a change after undo is a new step");
  await settle();
});

test("only one request at a time, then the latest model", async () => {
  const sent: number[] = [], waiting: ((answer: Answer) => void)[] = [];
  const editor = new Editor<Model, Result>(troughKind, sized(1), (model) => { sent.push(widthOf(model)); return new Promise((done) => waiting.push(done)); }, () => {});
  void editor.solve();
  for (const width of [2, 3, 4, 5]) editor.change(sized(width));
  assert.deepEqual(sent, [1]);
  waiting.shift()!(result(1));
  await settle();
  assert.deepEqual(sent, [1, 5]);
  assert.equal(editor.waiting, true);
  assert.equal(editor.result?.accuracy.mean, 1, "older results are shown while dragging");
  waiting.shift()!(result(5));
  await settle();
  assert.deepEqual(sent, [1, 5]);
  assert.equal(editor.waiting, false);
  editor.change(sized(6));
  assert.deepEqual(sent, [1, 5, 6]);
});

test("the last valid result stays while there is an error", async () => {
  let answer = result(1);
  const editor = new Editor<Model, Result>(troughKind, start, async () => answer, () => {});
  await editor.solve();
  answer = { failure: { code: "overlap", message: "…", objects: ["a"] } };
  editor.change(sized(2));
  await settle();
  assert.equal(editor.failure?.code, "overlap");
  assert.equal(editor.result?.accuracy.mean, 1);
  answer = result(3);
  editor.change(sized(3));
  await settle();
  assert.equal(editor.failure, null);
});

test("the selection ends with its object", () => {
  const editor = new Editor<Model, Result>(troughKind, start, async () => result(0), () => {});
  editor.select("probe");
  editor.change(remove(start, "probe"));
  assert.equal(editor.selected, null);
});
