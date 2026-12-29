// Start of the GUI: loads the model and connects its parts.
import { Drawing, type Visible } from "./drawing.ts";
import { remove } from "./edit.ts";
import { Editor } from "./editor.ts";
import { boundingBox } from "./geometry.ts";
import { listenToMouse } from "./mouse.ts";
import { Panel } from "./panel.ts";
import { loadModel, openFile, solve } from "./server.ts";
import { corners } from "./trough.ts";
import type { Failure } from "./types.ts";
import { View } from "./view.ts";

const get = <E extends Element>(id: string): E => document.getElementById(id) as unknown as E;
const svg = get<SVGSVGElement>("drawing"), message = get<HTMLElement>("message"), accuracy = get<HTMLElement>("accuracy");
const undo = get<HTMLButtonElement>("undo"), redo = get<HTMLButtonElement>("redo"), save = get<HTMLButtonElement>("save");
const open = get<HTMLButtonElement>("open"), file = get<HTMLInputElement>("file"), exportBem = get<HTMLButtonElement>("export");

const border = 72;  // pixels around the trough, for the labels

function showMessage(failure: Failure | null): void {
  message.textContent = failure?.message ?? "";
  message.hidden = failure === null;
}

function download(name: string, content: Blob): void {
  const link = document.createElement("a");
  link.href = URL.createObjectURL(content);
  link.download = name;
  link.click();
  setTimeout(() => URL.revokeObjectURL(link.href), 1000);
}

async function start(): Promise<void> {
  const view = new View();
  const drawing = new Drawing(svg, view);
  const visible: Visible = { equipotentials: true, fieldLines: true };
  const editor = new Editor(await loadModel(), solve, () => refresh());
  const redraw = () => drawing.draw(editor, visible);
  const panel = new Panel(get("panel"), editor, visible, redraw);

  function refresh(): void {
    redraw();
    panel.refresh();
    showMessage(editor.failure);
    document.body.classList.toggle("outdated", editor.failure !== null);
    svg.setAttribute("aria-busy", String(editor.waiting));
    undo.disabled = !editor.canUndo;
    redo.disabled = !editor.canRedo;
    exportBem.disabled = editor.failure !== null;
    const mean = editor.result?.accuracy.mean;
    accuracy.textContent = mean === undefined ? "" : `Accurate to ${mean.toExponential(0).replace("e-", " · 10⁻").replace(/\d+$/, (digits) => digits.replace(/\d/g, (d) => "⁰¹²³⁴⁵⁶⁷⁸⁹"[Number(d)]!))} V on average`;
  }

  const resize = () => view.resize(svg.clientWidth, svg.clientHeight);
  const fit = () => {
    resize();
    view.fit(boundingBox(corners(editor.model.trough)), border);
    redraw();
  };
  /** After the trough was dragged it may no longer fit. */
  const trough = { last: editor.model.trough };
  const fitAfterDrag = () => {
    if (editor.model.trough !== trough.last) fit();
    trough.last = editor.model.trough;
  };
  listenToMouse(svg, editor, view, redraw, fitAfterDrag);
  new ResizeObserver(() => fit()).observe(svg);

  undo.onclick = () => editor.undo();
  redo.onclick = () => editor.redo();
  get<HTMLButtonElement>("fit").onclick = fit;
  save.onclick = () => download("model.json", new Blob([JSON.stringify(editor.model, null, 2) + "\n"], { type: "application/json" }));
  exportBem.onclick = async () => {
    const response = await fetch("/model.bem");
    if (response.ok) download("model.bem", await response.blob());
    else showMessage(((await response.json()) as { error: Failure }).error);
  };
  open.onclick = () => file.click();
  const load = async (chosen: File) => {
    try {
      const model = await openFile(chosen.name, await chosen.text());
      editor.selected = null;
      editor.change(model);
      fitAfterDrag();
    } catch (failure) {
      showMessage(failure as Failure);
    }
  };
  /** One file after the other, so that the last one counts and not the one whose answer comes last. */
  let loading = Promise.resolve();
  const read = (chosen: File | undefined) => { if (chosen) loading = loading.then(() => load(chosen)); };
  file.onchange = () => { read(file.files?.[0]); file.value = ""; };
  document.addEventListener("dragover", (event) => event.preventDefault());
  document.addEventListener("drop", (event) => { event.preventDefault(); read(event.dataTransfer?.files[0]); });

  document.addEventListener("keydown", (event) => {
    if (event.target instanceof HTMLInputElement || event.target instanceof HTMLSelectElement) return;
    const command = event.ctrlKey || event.metaKey, key = event.key.toLowerCase();
    if (command && key === "z") event.shiftKey ? editor.redo() : editor.undo();
    else if (command && key === "y") editor.redo();
    else if ((key === "delete" || key === "backspace") && editor.selected !== null) editor.change(remove(editor.model, editor.selected));
    else if (key === "escape") editor.select(null);
    else return;
    event.preventDefault();
  });

  fit();
  refresh();
  await editor.solve();
}

start().catch((failure: Failure) => showMessage(failure));
