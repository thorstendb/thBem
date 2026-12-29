// The real page in Chrome, operated with mouse and keyboard. Skipped where there is no Chrome.
import assert from "node:assert/strict";
import { mkdtempSync, readFileSync, rmSync, writeFileSync } from "node:fs";
import { tmpdir } from "node:os";
import { join } from "node:path";
import { after, before, beforeEach, describe, test } from "node:test";
import type { EdgePlace, Electrode, MagnetModel, Model, Models, Point } from "../src/types.ts";
import { Browser, chrome } from "./browser.ts";
import { example, magnetExample } from "./examples.ts";
import { program, startProgram } from "./program.ts";

describe("in the browser", { skip: !program ? "THBEM is not set" : !chrome ? "Chrome is not installed" : false }, () => {
  let browser: Browser, stop = () => {};
  const folder = mkdtempSync(join(tmpdir(), "thbem-files-"));

  before(async () => {
    const running = await startProgram();
    stop = running.stop;
    browser = await Browser.open(running.address);
  });
  after(() => {
    browser?.close();
    stop();
    rmSync(folder, { recursive: true });
  });

  /** Waits until the lines belong to the model. */
  const settle = () => browser.until(`document.getElementById("drawing").getAttribute("aria-busy") === "false"`);
  /** The models as the program knows them, after the last change has arrived there. */
  const models = async (): Promise<Models> => {
    await settle();
    return browser.read(`fetch("/models").then((r) => r.json())`);
  };
  const model = async (): Promise<Model> => (await models()).trough;
  const magnets = async (): Promise<MagnetModel> => (await models()).magnets;
  const choose = async (name: string, text: string) => {
    const path = join(folder, name);
    writeFileSync(path, text);
    const { root } = await browser.send("DOM.getDocument");
    const { nodeId } = await browser.send("DOM.querySelector", { nodeId: root.nodeId, selector: "#file" });
    await browser.send("DOM.setFileInputFiles", { nodeId, files: [path] });
  };
  /** `arrived` tells when the page has read the file, so it must not be true before. */
  const open = async (name: string, text: string, arrived: string) => {
    assert.equal(await browser.read(arrived), false, `${name} could not be told from what was open before`);
    await choose(name, text);
    await browser.until(arrived);
    await settle();
  };
  const names = (...ids: string[]) => `[...document.querySelectorAll("tbody td:first-child")].map((cell) => cell.textContent).join() === "${ids}"`;
  /** Has an electrode with a name that no test uses, so that the start model is always read anew. */
  const other = JSON.stringify(example("block")).replaceAll("supply1", "other");
  beforeEach(async () => {
    await open("other.json", other, names("other", "supply2"));
    await open("start.json", JSON.stringify(example("start")), names("bottom", "top", "reference", "probe"));
    assert.deepEqual(await model(), example("start"));
  });

  /** Position of a model point on the screen */
  const at = ([x, y]: Point): Promise<Point> => browser.read(`(() => {
    const p = new DOMPoint(${x}, ${y}).matrixTransform(document.querySelector("#drawing g").getScreenCTM());
    return [p.x, p.y];
  })()`);
  const drag = async (from: Point, to: Point) => { await browser.drag(await at(from), await at(to)); await settle(); };
  const click = async (point: Point) => browser.click(await at(point));
  const press = async (text: string) => { await browser.read(`[...document.querySelectorAll("button")].find((b) => b.textContent === ${JSON.stringify(text)}).click()`); await settle(); };
  const field = (label: string) => `[...document.querySelectorAll("#panel label")].find((l) => l.firstChild.textContent === ${JSON.stringify(label)}).querySelector("input, select")`;
  const enter = async (label: string, value: string) => {
    await browser.read(`(() => {
      const field = ${field(label)};
      field.focus();
      field.value = ${JSON.stringify(value)};
      field.dispatchEvent(new Event("input"));
      field.dispatchEvent(new Event("change"));
      field.blur();
    })()`);
    await settle();
  };
  const heading = () => browser.read<string>(`document.querySelectorAll("#panel h2")[1].textContent`);
  const count = (selector: string) => browser.read<number>(`document.querySelectorAll(${JSON.stringify(selector)}).length`);
  const electrode = async (id: string) => (await model()).electrodes.find((e) => e.id === id)!;

  test("start: lines, electrodes and values", async () => {
    assert.equal(await count(".equipotential"), 19);
    assert.equal(await count(".field-line"), 20);
    assert.equal(await count("[data-id]"), 4);
    assert.equal(await browser.read(`[...document.querySelectorAll("tbody tr")].map((r) => r.innerText.replace(/\\s+/g, " ").trim()).join("; ")`),
      "bottom 30.000 V 50.000; top 0.000 V −50.000; reference 0.000 V; probe 15.000 V");
    assert.equal(await heading(), "Trough");
  });

  test("dragging the probe shows its voltage", async () => {
    await drag([0, 0], [2, 1.5]);
    const { x, y } = (await electrode("probe")) as Electrode & { x: number; y: number };
    assert.ok(Math.abs(x - 2) < 0.02 && Math.abs(y - 1.5) < 0.02);
    assert.match(await browser.read(`document.querySelector("tbody tr:last-child").innerText`), /7\.[45]\d\d V/);
    assert.equal(await heading(), "Measuring electrode");
  });

  test("a click selects and changes nothing", async () => {
    await click([3, -3]);
    assert.equal(await heading(), "Supply electrode");
    assert.equal(await browser.read(`${field("Voltage")}.value`), "30");
    await click([2, 1]);
    assert.equal(await heading(), "Trough");
    assert.deepEqual(await model(), example("start"));
    assert.equal(await browser.read(`document.getElementById("undo").disabled`), false, "opening the file can be undone");
  });

  test("the size of the trough, undo and redo", async () => {
    const before = await browser.read<string>(`document.querySelector("#drawing g").getAttribute("transform")`);
    await drag([5, 0], [6, 0]);
    const wide = await model();
    assert.deepEqual(wide.trough, { shape: "rectangle", width: 12, height: 6 });
    assert.notEqual(await browser.read(`document.querySelector("#drawing g").getAttribute("transform")`), before, "the view fits again");
    await browser.key("z", 2);
    assert.deepEqual(await model(), example("start"));
    await browser.key("z", 2 | 8);
    assert.deepEqual(await model(), wide);
  });

  test("a new electrode, moved to the wall and made longer there", async () => {
    await press("Supply");
    const added = (await electrode("supply1")) as Electrode & { x: number; y: number };
    assert.equal(added.place, "free");
    await enter("Voltage", "12,5");
    await drag([added.x, added.y], [-6, 0.5]);
    const onWall = (await electrode("supply1")) as Electrode & EdgePlace;
    assert.deepEqual([onWall.role === "supply" && onWall.voltage, onWall.place, onWall.side], [12.5, "edge", "left"]);
    const length = Number(onWall.length);
    await drag([-5, onWall.center + length / 2], [-5, onWall.center + length / 2 + 1]);
    assert.ok(Math.abs(Number(((await electrode("supply1")) as EdgePlace).length) - length - 1) < 0.02);
    await browser.key("Delete");
    assert.equal((await model()).electrodes.length, 4);
  });

  test("an obstacle bends the lines, its shape and conductivity can be changed", async () => {
    await press("Obstacle");
    await enter("Conductivity", "8");
    await enter("Shape", "rectangle");
    await enter("Width", "2");
    await enter("Angle", "30");
    const { obstacles } = await model();
    assert.equal(obstacles.length, 1);
    assert.deepEqual({ ...obstacles[0], x: 0, y: 0, height: 0 }, { id: "obstacle1", shape: "rectangle", x: 0, y: 0, width: 2, height: 0, angle: 30, conductivity: 8 });
    assert.equal(await count(".handle:not(.adds)"), 5);
  });

  test("errors mark the object and keep the lines", async () => {
    await click([0, 0]);
    await enter("Shape", "circle");
    await enter("y", "2.9");
    assert.match(await browser.read(`document.getElementById("message").textContent`), /probe/);
    assert.equal(await browser.read(`document.getElementById("message").hidden`), false);
    assert.ok((await count(".wrong")) >= 1);
    assert.equal(await count(".equipotential"), 19);
    assert.equal(await browser.read(`document.getElementById("export").disabled`), true);
    await enter("y", "1");
    assert.equal(await browser.read(`document.getElementById("message").hidden`), true);
  });

  test("corners of a free trough are dragged, added and removed", async () => {
    await enter("Shape", "polygon");
    await drag([-5, 3], [-3, 2]);
    const { trough } = await model();
    assert.ok(trough.shape === "polygon" && Math.abs(trough.points[3]![0] + 3) < 0.02 && trough.points.length === 4);
    await drag([5, 0], [6, 0.5]);
    const five = (await model()).trough;
    assert.ok(five.shape === "polygon" && five.points.length === 5);
    const corner = await at(five.points[2]!);
    await browser.click(corner);
    await browser.click(corner);
    const again = (await model()).trough;
    assert.ok(again.shape === "polygon" && again.points.length === 4);
  });

  test("lines can be hidden and adjusted", async () => {
    await enter("Spacing", "5");
    await enter("Number", "7");
    assert.deepEqual((await model()).display, { spacing: 5, fieldLines: 7 });
    assert.deepEqual([await count(".equipotential"), await count(".field-line")], [5, 7]);
    await browser.read(`document.querySelectorAll("#panel input[type=checkbox]").forEach((box) => box.click())`);
    assert.deepEqual([await count(".equipotential"), await count(".field-line")], [0, 0]);
    await browser.read(`document.querySelectorAll("#panel input[type=checkbox]").forEach((box) => box.click())`);
    await enter("Spacing", "");
    assert.deepEqual((await model()).display, { fieldLines: 7 });
  });

  test("another reference and another name", async () => {
    await enter("Voltages from", "probe");
    assert.match(await browser.read(`document.querySelector("tbody tr").innerText`), /15\.000 V/);
    await click([0, 0]);
    await enter("Name", "needle");
    const { reference, electrodes } = await model();
    assert.deepEqual([reference, electrodes[3]!.id], ["needle", "needle"]);
    assert.equal(await heading(), "Measuring electrode", "it stays selected");
  });

  test("files", async () => {
    await open("hexagon.json", JSON.stringify(example("hexagon")), names("supply1", "supply2", "probe1"));
    assert.deepEqual(await model(), example("hexagon"));
    await open("broken.json", "{", `document.getElementById("message").textContent.includes("JSON")`);
    assert.deepEqual(await model(), example("hexagon"));
    await open("import.bem", readFileSync(new URL("../../examples/start.bem", import.meta.url), "utf8"), names("supply1", "supply2"));
    assert.deepEqual((await model()).electrodes.map((e) => e.role === "supply" && e.voltage), [30, 0]);
    assert.ok((await count(".equipotential")) > 5);
  });

  test("of two files opened in quick succession the last one counts", async () => {
    await browser.read(`(() => {
      const real = window.fetch;
      window.fetch = async (...request) => {  // the answer for the first file takes longer
        window.fetch = real;
        await new Promise((done) => setTimeout(done, 300));
        const response = await real(...request);
        window.firstAnswered = true;
        return response;
      };
    })()`);
    await choose("first.json", JSON.stringify(example("block")));
    await choose("last.json", JSON.stringify(example("hexagon")));
    await browser.until("window.firstAnswered");
    await new Promise((done) => setTimeout(done, 200));
    await browser.until(names("supply1", "supply2", "probe1"));
    assert.deepEqual(await model(), example("hexagon"));
  });

  // --- Magnets ---

  const openMagnets = async () => {
    await press("Magnets");
    if (await browser.read(`document.querySelector("tbody td")?.textContent === "probe1"`)) await open("coil.json", JSON.stringify(magnetExample("coil")), names("inside", "outside"));
    await open("magnets.json", JSON.stringify(magnetExample("start")), names("probe1"));
  };

  test("two tabs with their own model, steps and view", async () => {
    await enter("Width", "11");
    const transform = () => browser.read<string>(`document.querySelector("#drawing g").getAttribute("transform")`);
    const mouse = await at([1, 1]);
    await browser.send("Input.dispatchMouseEvent", { type: "mouseWheel", x: mouse[0], y: mouse[1], deltaX: 0, deltaY: -200 });
    await click([0, 0]);
    const before = await transform();
    await openMagnets();
    assert.deepEqual(await models(), { active: "magnets", trough: { ...example("start"), trough: { ...example("start").trough, width: 11 } }, magnets: magnetExample("start") });
    assert.deepEqual([await count(".flux") > 20, await count(".equipotential"), await count("[role=tab][aria-selected=true]"), await heading()], [true, 0, 1, "Window"]);
    assert.equal(await browser.read(`document.getElementById("export").hidden`), true, ".bem files describe a trough");
    assert.match(await browser.read(`document.getElementById("accuracy").textContent`), /^Accurate to \d · 10⁻\S+ mT on average$/);

    await press("Trough");
    assert.deepEqual([await transform(), await heading(), (await models()).active], [before, "Measuring electrode", "trough"]);
    assert.equal(await browser.read(`document.getElementById("export").hidden`), false);
    await browser.key("z", 2);
    assert.deepEqual([(await model()).trough, await magnets()], [example("start").trough, magnetExample("start")]);

    await press("Magnets");
    await browser.send("Page.reload");
    await browser.until(`document.querySelector(".flux")`);
    assert.equal(await heading(), "Window", "the tab is still open after loading the page again");
  });

  test("a file opens the tab it belongs to", async () => {
    await openMagnets();
    await open("hexagon.json", JSON.stringify(example("hexagon")), names("supply1", "supply2", "probe1"));
    assert.equal((await models()).active, "trough");
    await open("horseshoe.json", JSON.stringify(magnetExample("horseshoe")), `${names("probe1")} && document.querySelectorAll(".flux").length > 30`);
    assert.deepEqual(await models(), { active: "magnets", trough: example("hexagon"), magnets: magnetExample("horseshoe") });
    assert.equal(await count(".magnet path.north") + (await count(".magnet path.south")), 2);
  });

  test("a probe shows strength and direction of the field", async () => {
    await openMagnets();
    assert.match(await browser.read(`document.querySelector("tbody tr").innerText.replace(/\\s+/g, " ")`), /^probe1 258\.8 mT 0\.0°$/);
    await drag([0, 0], [-4, 3]);
    assert.match(await browser.read(`document.querySelector("tbody tr").innerText.replace(/\\s+/g, " ")`), /^probe1 \d+\.\d mT −?1[78]\d\.\d°$/, "above the magnet the field runs backwards");
    assert.equal(await heading(), "Probe");
  });

  test("magnets, iron and wires are added and changed", async () => {
    await openMagnets();
    await press("Wire");
    assert.equal(await heading(), "Wire");
    await enter("Current", "-250");
    assert.equal(await count(".wire path.sign"), 1, "a cross, the current flows away");
    await press("Iron");
    await enter("Permeability", "0");
    await enter("Shape", "circle");
    await press("Magnet");
    await enter("Remanence", "0,4");
    await enter("Shape", "circle");
    await enter("Direction", "90");
    const now = await magnets();
    assert.equal(now.wires[0]!.current, -250);
    assert.deepEqual([now.obstacles[1]!.shape, now.obstacles[1]!.permeability], ["circle", 0]);
    const added = now.magnets[1]!;
    assert.ok(added.shape === "circle" && added.remanence === 0.4 && added.direction === 90);
    const handle = await browser.read<Point>(`(() => {
      const mark = [...document.querySelectorAll(".handle")].find((h) => h.textContent === "Direction").querySelector(".hit").getBoundingClientRect();
      return [mark.x + mark.width / 2, mark.y + mark.height / 2];
    })()`);
    await browser.drag(handle, await at([added.x - 3, added.y]));
    await settle();
    const turned = (await magnets()).magnets[1]!;
    assert.ok(turned.shape === "circle" && Math.abs(turned.direction! - 180) < 1);
    await browser.key("Delete");
    assert.equal((await magnets()).magnets.length, 1);
  });

  test("a magnet is dragged, an overlap is an error", async () => {
    await openMagnets();
    await drag([-4, 0], [-4, 1]);
    const moved = (await magnets()).magnets[0]!;
    assert.ok(moved.shape === "rectangle" && Math.abs(moved.y - 1) < 0.02);
    const lines = await count(".flux");
    await drag([-4, 1], [2, 1]);
    assert.match(await browser.read(`document.getElementById("message").textContent`), /magnet1.*iron1|iron1.*magnet1/);
    assert.deepEqual([await count(".body.wrong"), await count(".flux")], [2, lines]);
    await browser.key("z", 2);
    await settle();
    assert.equal(await browser.read(`document.getElementById("message").hidden`), true);
  });

  test("the window and the number of lines", async () => {
    await openMagnets();
    await click([-8, 4]);
    await enter("Width", "24");
    await enter("Number", "60");
    const now = await magnets();
    assert.deepEqual([now.window, now.display], [{ width: 24, height: 12 }, { lines: 60 }]);
    assert.ok((await count(".flux")) > 50);
    await browser.read(`document.querySelector("#panel input[type=checkbox]").click()`);
    assert.deepEqual([await count(".flux"), await browser.read(`document.querySelector(".arrows").getAttribute("d")`)], [0, ""]);
    await browser.read(`document.querySelector("#panel input[type=checkbox]").click()`);
    await enter("Number", "");
    assert.equal("display" in (await magnets()), false);
  });

  test("zoom with the wheel, moving the view, fit", async () => {
    const transform = () => browser.read<string>(`document.querySelector("#drawing g").getAttribute("transform")`);
    const before = await transform(), fixed = await at([1, 1]);
    await browser.send("Input.dispatchMouseEvent", { type: "mouseWheel", x: fixed[0], y: fixed[1], deltaX: 0, deltaY: -200 });
    await browser.until(`document.querySelector("#drawing g").getAttribute("transform") !== "${before}"`);
    const after = await at([1, 1]);
    assert.ok(Math.hypot(after[0] - fixed[0], after[1] - fixed[1]) < 1, "the mouse has whole pixels");
    await drag([1.2, 1.2], [2, 2]);
    assert.ok(Math.hypot(...(await at([1, 1]).then((p) => [p[0] - fixed[0], p[1] - fixed[1]]))) > 50);
    assert.deepEqual(await model(), example("start"));
    await press("Fit");
    assert.equal(await transform(), before);
  });

  test("no errors in the console", () => assert.deepEqual(browser.errors, []));
});
