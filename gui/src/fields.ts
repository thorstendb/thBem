// Building blocks of the panels: input fields that read from the model of an editor and write to it.
import type { Editor } from "./editor.ts";
import type { Kind, Named } from "./kind.ts";
import { moduleOf, shapes } from "./shapes/index.ts";
import type { Field } from "./shapes/shape.ts";
import type { Shape, ShapeName } from "./types.ts";

export type Child = Node | string;

export function html<K extends keyof HTMLElementTagNameMap>(name: K, properties: Partial<HTMLElementTagNameMap[K]> = {}, ...children: Child[]): HTMLElementTagNameMap[K] {
  const result = Object.assign(document.createElement(name), properties);
  result.append(...children);
  return result;
}

export const shapeChoices = Object.entries(shapes).map(([name, { label }]) => [name, label] as [ShapeName, string]);
export const cornerHint = (): HTMLElement => html("p", {}, "Drag the corners. Small dots add a corner, a double click removes one.");

const shown = (value: number | undefined): string => (value === undefined ? "" : String(Number(value.toPrecision(7))));

export interface NumberOptions {
  unit?: string | undefined;
  /** What an empty field means. Without it the field must not be empty. */
  empty?: string;
}

export class Fields<M, R> {
  readonly editor: Editor<M, R>;
  #updates: (() => void)[] = [];

  constructor(editor: Editor<M, R>) { this.editor = editor; }

  /** Forgets all fields, before new ones are built. */
  clear(): void { this.#updates = []; }
  /** Brings the values of all fields up to date. */
  update(): void { for (const update of this.#updates) update(); }

  number(label: string, get: (model: M) => number | undefined, set: (model: M, value: number | undefined) => M, options: NumberOptions = {}): HTMLElement {
    const input = html("input", { type: "text", inputMode: "decimal", placeholder: options.empty ?? "", autocomplete: "off" });
    const step = {};  // everything typed into this field is one step for undo
    input.oninput = () => {
      const text = input.value.trim().replace(",", ".").replace("−", "-");
      const value = text === "" ? undefined : Number(text);
      const valid = value === undefined ? options.empty !== undefined : Number.isFinite(value);
      input.classList.toggle("wrong", !valid);
      if (valid) this.editor.change(set(this.editor.model, value), step);
    };
    const update = () => {
      input.classList.remove("wrong");
      input.value = shown(get(this.editor.model));
    };
    input.onblur = update;
    input.onkeydown = (event) => { if (event.key === "Enter") input.select(); };
    this.#updates.push(() => { if (document.activeElement !== input) update(); });
    return html("label", {}, html("span", {}, label), input, html("small", {}, options.unit ?? ""));
  }

  choice(label: string, choices: [string, string][], get: (model: M) => string, set: (model: M, value: string) => M): HTMLElement {
    const select = html("select", {}, ...choices.map(([value, text]) => html("option", { value, textContent: text })));
    select.onchange = () => this.editor.change(set(this.editor.model, select.value));
    this.#updates.push(() => { select.value = get(this.editor.model); });
    return html("label", {}, html("span", {}, label), select);
  }

  /** For what is shown; it does not belong to the model. */
  checkbox(label: string, checked: boolean, set: (checked: boolean) => void): HTMLElement {
    const input = html("input", { type: "checkbox", checked });
    input.onchange = () => set(input.checked);
    return html("label", { className: "check" }, input, html("span", {}, label));
  }

  /** The fields of a rectangle, a free shape or another part of the model */
  all(fields: Field<M>[]): HTMLElement[] {
    return fields.map(({ label, unit, get, set }) => this.number(label, get, (model, value) => (value === undefined ? model : set(model, value)), { unit }));
  }
}

/** Fields for one object. They use the object as it is now, not as it was when the fields were built. */
export class ItemFields<M, R, I extends Named> {
  readonly #fields: Fields<M, R>;
  readonly #kind: Kind<M, I>;
  #id: string;

  constructor(fields: Fields<M, R>, kind: Kind<M, I>, id: string) {
    this.#fields = fields;
    this.#kind = kind;
    this.#id = id;
  }

  /** `get` returns undefined and `set` the same object if the field does not fit to the object. */
  number(label: string, get: (item: I) => number | undefined, set: (item: I, value: number) => I, unit?: string): HTMLElement {
    return this.#fields.number(label, this.#read(get, undefined), (model, value) => (value === undefined ? model : this.#write(model, (item) => set(item, value))), { unit });
  }
  choice(label: string, choices: [string, string][], get: (item: I) => string, set: (item: I, value: string, model: M) => I): HTMLElement {
    return this.#fields.choice(label, choices, this.#read(get, ""), (model, value) => this.#write(model, (item) => set(item, value, model)));
  }
  /** All fields of its shape */
  shape(shape: Shape, get: (item: I) => Shape | undefined, set: (item: I, shape: Shape) => I): HTMLElement[] {
    const fields = (moduleOf(shape).fields as Field<Shape>[]).map((field) =>
      this.number(field.label, (item) => { const now = get(item); return now && field.get(now); }, (item, value) => { const now = get(item); return now ? set(item, field.set(now, value)) : item; }, field.unit));
    return shape.shape === "polygon" ? [...fields, cornerHint()] : fields;
  }

  name(): HTMLElement {
    const editor = this.#fields.editor;
    const name = html("input", { type: "text", value: this.#id, autocomplete: "off", spellcheck: false });
    name.onchange = () => {
      const wanted = name.value.trim(), renamed = this.#kind.rename(editor.model, this.#id, wanted);
      if (renamed === editor.model) return void (name.value = this.#id);
      editor.selected = this.#id = wanted;
      editor.change(renamed);
    };
    return html("label", {}, html("span", {}, "Name"), name, html("small"));
  }
  removal(): HTMLElement {
    const editor = this.#fields.editor;
    return html("button", { type: "button", className: "delete", textContent: "Delete", title: "Delete key", onclick: () => editor.change(this.#kind.remove(editor.model, this.#id)) });
  }

  #read<T>(get: (item: I) => T, otherwise: T): (model: M) => T {
    return (model) => { const item = this.#kind.find(model, this.#id); return item ? get(item) : otherwise; };
  }
  #write(model: M, set: (item: I) => I): M {
    const item = this.#kind.find(model, this.#id);
    if (!item) return model;
    const changed = set(item);
    return changed === item ? model : this.#kind.replace(model, this.#id, changed);
  }
}

/** The buttons for new objects. `insert` returns the new model and the name of the new object. */
export function newObjects<M, R, N>(editor: Editor<M, R>, insert: (model: M, what: N) => { model: M; id: string }, buttons: [label: string, what: N, hint: string][]): HTMLElement {
  return html("section", {}, html("h2", {}, "Add"), html("div", { className: "row" }, ...buttons.map(([label, what, hint]) =>
    html("button", { type: "button", textContent: label, title: hint, onclick: () => {
      const added = insert(editor.model, what);
      editor.change(added.model);
      editor.select(added.id);
    } }))));
}

/** The table of measured values. A click on a row selects its object. */
export function valueTable<M, R>(editor: Editor<M, R>, head: [text: string, hint?: string][], rows: [id: string, ...values: string[]][]): Child[] {
  return [
    html("h2", {}, "Values"),
    html("table", {},
      html("thead", {}, html("tr", {}, ...head.map(([text, title = ""]) => html("th", { title }, text)))),
      html("tbody", {}, ...rows.map(([id, ...values]) =>
        html("tr", { className: id === editor.selected ? "selected" : "", onclick: () => editor.select(id) }, ...[id, ...values].map((value) => html("td", {}, value)))))),
  ];
}
