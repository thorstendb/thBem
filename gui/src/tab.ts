// One tab: a model with everything that shows and changes it. Only the drawing and the panel of the active
// tab are part of the page.
import { type Answer, Editor } from "./editor.ts";
import { boundingBox } from "./geometry.ts";
import type { Kind } from "./kind.ts";
import { listenToMouse } from "./mouse.ts";
import type { Failure } from "./types.ts";
import { View } from "./view.ts";

const border = 72;  // pixels around the trough or window, for the labels

export interface Description<M, R> {
  kind: Kind<M>;
  model: M;
  solve: (model: M) => Promise<Answer<R>>;
  /** For screen readers */
  label: string;
  /** Unit of the accuracy */
  unit: string;
  drawing: (svg: SVGSVGElement, view: View) => { draw(editor: Editor<M, R>): void };
  panel: (root: HTMLElement, editor: Editor<M, R>, redraw: () => void) => { refresh(): void };
}

/** What the page has to know about a tab, whatever its model looks like. */
export interface Tab {
  readonly svg: SVGSVGElement;
  readonly panel: HTMLElement;
  readonly canUndo: boolean;
  readonly canRedo: boolean;
  readonly waiting: boolean;
  readonly failure: Failure | null;
  /** The model as the content of a file */
  readonly file: string;
  /** For example "2 · 10⁻⁷ V", empty without a result or if nothing had to be approximated */
  readonly accuracy: string;
  refresh(): void;
  solve(): Promise<void>;
  fit(): void;
  undo(): void;
  redo(): void;
  removeSelected(): boolean;
  deselect(): void;
}

const superscript = (digits: string): string => digits.replace(/\d/g, (digit) => "⁰¹²³⁴⁵⁶⁷⁸⁹"[Number(digit)]!);
export const formatAccuracy = (value: number): string => {
  const [digit, exponent] = value.toExponential(0).split("e") as [string, string];
  return exponent === "+0" ? digit : `${digit} · 10${exponent.startsWith("-") ? "⁻" : ""}${superscript(exponent.slice(1))}`;
};

/** `changed` is called after every change of model, selection or result. */
export function createTab<M, R extends { accuracy: { mean: number } }>(description: Description<M, R>, changed: () => void): Tab & { open(model: M): void } {
  const { kind, unit, label } = description;
  const svg = document.createElementNS("http://www.w3.org/2000/svg", "svg");
  svg.id = "drawing";
  svg.setAttribute("role", "application");
  svg.setAttribute("aria-label", label);
  const root = document.createElement("aside");
  root.id = "panel";

  const view = new View();
  const drawing = description.drawing(svg, view);
  const refresh = () => {
    redraw();
    panel.refresh();
    svg.setAttribute("aria-busy", String(editor.waiting));
    changed();
  };
  const editor = new Editor<M, R>(kind, description.model, description.solve, refresh);
  const redraw = () => drawing.draw(editor);
  const panel = description.panel(root, editor, redraw);

  /** The trough or window as it was when the view was fitted to it */
  let fitted = "";
  const fit = () => {
    const box = boundingBox(kind.frame(editor.model));
    fitted = JSON.stringify(box);
    view.fit(box, border);
    redraw();
  };
  /** After the trough or window was dragged it may no longer fit. */
  const fitAgain = () => { if (JSON.stringify(boundingBox(kind.frame(editor.model))) !== fitted) fit(); };
  listenToMouse(svg, editor, view, redraw, fitAgain);

  // While another tab is shown there is no size. Whoever comes back finds the same part of the drawing.
  let width = 0, height = 0;
  new ResizeObserver(() => {
    const { clientWidth, clientHeight } = svg;
    if (!clientWidth || !clientHeight || (clientWidth === width && clientHeight === height)) return;
    view.resize((width = clientWidth), (height = clientHeight));
    fit();
  }).observe(svg);

  return {
    svg,
    panel: root,
    get canUndo() { return editor.canUndo; },
    get canRedo() { return editor.canRedo; },
    get waiting() { return editor.waiting; },
    get failure() { return editor.failure; },
    get file() { return JSON.stringify(editor.model, null, 2) + "\n"; },
    get accuracy() { return editor.result?.accuracy.mean ? `${formatAccuracy(editor.result.accuracy.mean)} ${unit}` : ""; },
    refresh,
    solve: () => editor.solve(),
    fit,
    undo: () => editor.undo(),
    redo: () => editor.redo(),
    removeSelected() {
      if (editor.selected === null) return false;
      editor.change(kind.remove(editor.model, editor.selected));
      return true;
    },
    deselect: () => editor.select(null),
    open(model) {
      editor.selected = null;
      editor.change(model);
      fit();
    },
  };
}
