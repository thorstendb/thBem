// The GUI and the real program together, without a browser.
import assert from "node:assert/strict";
import { spawnSync } from "node:child_process";
import { request } from "node:http";
import { after, before, describe, test } from "node:test";
import { changeRole, changeShape, find, handlesOf, insert, isElectrode, isOnEdge, moveItem, replace, shapeOf } from "../src/edit.ts";
import { add, between, scale } from "../src/geometry.ts";
import { loadModel, openFile, solve } from "../src/server.ts";
import { moduleOf, shapes } from "../src/shapes/index.ts";
import { convertTrough, endsOf } from "../src/trough.ts";
import type { Failure, Model, Point, Result, ShapeName } from "../src/types.ts";
import { example, examples } from "./examples.ts";
import { program, startProgram } from "./program.ts";

describe("with the program", { skip: program ? false : "THBEM is not set" }, () => {
  let address = "", stop = () => {};
  const browserFetch = globalThis.fetch;

  before(async () => {
    ({ address, stop } = await startProgram());
    globalThis.fetch = (path, options) => browserFetch(new URL(String(path), address), options);  // as in a page of the program
  });
  after(() => { stop(); globalThis.fetch = browserFetch; });

  const solved = async (model: Model): Promise<Result> => {
    const answer = await solve(model);
    if ("failure" in answer) throw new Error(answer.failure.message);
    return answer.result;
  };
  /** The model may be impossible, for example with overlapping objects, but the program must understand it. */
  const understood = async (model: Model) => {
    const answer = await solve({ ...model, display: { spacing: 1000, fieldLines: 0 } });  // without lines it is faster
    if ("failure" in answer) assert.ok(!["invalid_json", "invalid_model", "internal", "stopped", "unknown_side", "invalid_value"].includes(answer.failure.code), answer.failure.message + JSON.stringify(model));
  };

  test("page and start model", async () => {
    const page = await fetch("/");
    assert.match(page.headers.get("content-type")!, /text\/html/);
    const text = await page.text();
    assert.match(text, /<title>thBem<\/title>/);
    assert.doesNotMatch(text, /\/\* (style|script) \*\/|https?:\/\/(?!www\.w3\.org\/2000\/svg)/, "nothing is loaded from elsewhere");
    assert.deepEqual(await loadModel(), example("start"));
  });

  test("every example is solved and becomes the current model", async () => {
    for (const { model } of examples) {
      const result = await solved(model);
      assert.ok(result.equipotentials.length > 5 && result.fieldLines.length > 5);
      for (const { path } of [...result.equipotentials, ...result.fieldLines]) assert.equal(path.length % 3, 1);
      assert.deepEqual(result.electrodes.map((e) => e.id), model.electrodes.map((e) => e.id));
      assert.deepEqual(await loadModel(), model);
    }
  });

  test("GUI and program agree where the electrodes are", async () => {
    let checked = 0;
    for (const { model } of examples) {
      const { reference: _reference, ...bare } = model;
      const probes: { on: string; at: Point }[] = [];
      for (const electrode of model.electrodes) {
        if (isOnEdge(electrode)) {
          const [a, b] = endsOf(model.trough, electrode)!;
          for (const part of [0.01, 0.5, 0.99]) probes.push({ on: electrode.id, at: between(a, b, part) });
        } else if (shapeOf(electrode).shape !== "point") {
          const shape = shapeOf(electrode), outline = moduleOf(shape).outline(shape), count = outline.length;
          // Points in the metal close to the outline. An arc is curved, so its points lie on the center line.
          outline.forEach((p, i) => probes.push({ on: electrode.id, at: shape.shape === "arc" ? between(p, outline[count - 1 - i]!, 0.5)
            : between(p, between(outline.at(i - 1)!, outline[(i + 1) % count]!, 0.5), 0.05) }));
        }
      }
      const extended: Model = { ...bare, electrodes: [...bare.electrodes, ...probes.map(({ at: [x, y] }, i) => ({ id: `test${i}`, role: "measure", place: "free", shape: "point", x, y }) as const)] };
      const values = new Map((await solved(extended)).electrodes.map((e) => [e.id, e.voltage]));
      probes.forEach(({ on, at }, i) => {
        const difference = Math.abs(values.get(`test${i}`)! - values.get(on)!);
        assert.ok(difference < 1e-3, `${on} at ${at}: ${difference} V away`);
        ++checked;
      });
    }
    assert.ok(checked > 50);
  });

  test("the program understands everything the GUI can do", async () => {
    for (const { model } of examples) {
      const items = [...model.electrodes, ...model.obstacles];
      for (const { id } of items) {
        for (const by of [[0.5, 0.3], [30, 0], [0, -30]] as Point[]) await understood(moveItem(model, id, by, 0.1));
        for (const { at, drag, remove } of handlesOf(model, id)) {
          await understood(drag(add(at, [0.21, -0.13]), 10));
          if (remove) await understood(remove());
        }
        const item = find(model, id)!;
        const names = (Object.keys(shapes) as ShapeName[]).filter((name) => isElectrode(item) || name !== "point");
        for (const name of names) await understood(replace(model, id, changeShape(model, item, name)));
        if (isElectrode(item)) {
          await understood(replace(model, id, changeShape(model, item, "edge")));
          await understood(replace(model, id, changeRole(item, item.role === "supply" ? "measure" : "supply")));
        }
      }
      for (const { at, drag, remove } of [...handlesOf(model, null), ...handlesOf(convertTrough(model, "polygon"), null)]) {
        await understood(drag(scale(at, 1.1), 10));
        if (remove) await understood(remove());
      }
      await understood(convertTrough(model, model.trough.shape === "polygon" ? "rectangle" : "polygon"));
    }
  });

  test("new objects can be calculated at once", async () => {
    for (const { model } of examples) {
      let now = model;
      for (const kind of ["supply", "measure", "obstacle"] as const) await solved((now = insert(now, kind).model));
    }
  });

  test("a free trough gives the same result", async () => {
    const model = example("everything"), free = convertTrough(model, "polygon");
    const [a, b] = [await solved(model), await solved(free)];
    a.electrodes.forEach((e, i) => assert.ok(Math.abs(e.voltage! - b.electrodes[i]!.voltage!) < 1e-6));
  });

  test("opening files", async () => {
    const model = example("hexagon");
    assert.deepEqual(await openFile("model.json", JSON.stringify(model)), model);
    const overlapping = { ...model, obstacles: [model.obstacles[0]!, { ...model.obstacles[0]!, id: "twin" }] };
    assert.deepEqual(await openFile("model.json", JSON.stringify(overlapping)), overlapping, "can be corrected in the GUI");
    assert.deepEqual(await loadModel(), model, "but does not become the current model");
    const { obstacles: _obstacles, ...short } = example("start");
    assert.deepEqual((await openFile("model.json", JSON.stringify(short))).obstacles, []);
    await assert.rejects(openFile("model.json", "{"), { code: "invalid_json" });
    await assert.rejects(openFile("model.json", '{"version": 7}'), { code: "invalid_model" });
    await assert.rejects(openFile("model.bem", ".type:\nnonsense\n"), (failure: Failure) => /Line 2/.test(failure.message));
  });

  test("export and import", async () => {
    await solved(example("block"));
    const response = await fetch("/model.bem");
    assert.match(response.headers.get("content-disposition")!, /model\.bem/);
    const imported = await openFile("block.bem", await response.text());
    assert.equal(imported.obstacles.length, 1);
    assert.equal(imported.obstacles[0]!.conductivity, 8);
    assert.deepEqual(await loadModel(), imported);
    await solved(imported);
  });

  test("status of the answers", async () => {
    const status = async (path: string, body?: string) => (await fetch(path, body === undefined ? {} : { method: "POST", body })).status;
    const { trough, version } = example("start");
    assert.equal(await status("/solve", "nonsense"), 400);
    assert.equal(await status("/solve", JSON.stringify({ version, trough, electrodes: [] })), 422);
    assert.equal(await status("/import", "nonsense"), 400);
    assert.equal(await status("/nothing"), 404);
    assert.equal(await status("/solve", " ".repeat(5 << 20)), 413);
  });

  /** fetch does not allow to change the host. */
  const statusFor = (headers: Record<string, string>) => new Promise<number>((done, failed) => {
    request(new URL("/model", address), { headers }, (response) => { response.resume(); done(response.statusCode!); }).on("error", failed).end();
  });
  test("only pages of the program itself are served", async () => {
    const { host, port } = new URL(address);
    assert.equal(await statusFor({}), 200);
    assert.equal(await statusFor({ Host: `localhost:${port}`, Origin: `http://localhost:${port}` }), 200);
    assert.equal(await statusFor({ Host: `evil.example:${port}` }), 403);
    assert.equal(await statusFor({ Host: "127.0.0.1.evil.example" }), 403);
    assert.equal(await statusFor({ Host: host, Origin: "http://evil.example" }), 403);
    assert.equal(await statusFor({ Host: host, Origin: "null" }), 403);
  });

  test("many requests at once", async () => {
    const results = await Promise.all(examples.flatMap(({ model }) => [solved(model), solved(model)]));
    results.forEach((result, i) => { if (i % 2) assert.deepEqual(result, results[i - 1]); });
  });

  test("a port that is in use", () => {
    const second = spawnSync(program!, ["--port", new URL(address).port], { encoding: "utf8", timeout: 5000 });
    assert.equal(second.status, 1);
    assert.match(second.stderr, /--port/);
  });

  test("command line", () => {
    const run = (...options: string[]) => spawnSync(program!, options, { encoding: "utf8", timeout: 5000 });
    assert.match(run("--version").stdout, /^thbem (0|[1-9]\d*)\.(0|[1-9]\d*)\.(0|[1-9]\d*)(-[0-9A-Za-z.-]+)?\r?\n$/, "a semantic version");  // Windows adds \r
    assert.match(run("--help").stdout, /--export/);
    for (const wrong of [["--nothing"], ["--port", "x"], ["--port", "70000"], ["file.json"], ["-i", "missing.json"], ["-o", "result.txt"]]) {
      const { status, stdout, stderr } = run(...wrong);
      assert.deepEqual([status, stdout, stderr.startsWith("thbem: ")], [1, "", true], wrong.join(" "));
    }
  });
});
