// The panel on the right: input fields for the selected object, new objects, lines and measured values.
// It is only built again if other fields are needed; otherwise the values in the fields are updated.
import type { Visible } from "./drawing.ts";
import { formatVoltage } from "./drawing.ts";
import { changeRole, changeShape, find, insert, isElectrode, isOnEdge, type Item, type NewItem, remove, rename, replace, shapeOf, withShape } from "./edit.ts";
import type { Editor } from "./editor.ts";
import { moduleOf, shapes } from "./shapes/index.ts";
import type { Field } from "./shapes/shape.ts";
import { convertTrough, sides, troughFields } from "./trough.ts";
import type { EdgePlace, Electrode, Model, ShapeName } from "./types.ts";
import { sideNames } from "./types.ts";

type Child = Node | string;

function html<K extends keyof HTMLElementTagNameMap>(name: K, properties: Partial<HTMLElementTagNameMap[K]> = {}, ...children: Child[]): HTMLElementTagNameMap[K] {
  const result = Object.assign(document.createElement(name), properties);
  result.append(...children);
  return result;
}

const shapeLabels = Object.entries(shapes).map(([name, { label }]) => [name, label] as [ShapeName, string]);
const shown = (value: number | undefined): string => (value === undefined ? "" : String(Number(value.toPrecision(7))));

export class Panel {
  readonly #root: HTMLElement;
  readonly #editor: Editor;
  readonly #visible: Visible;
  readonly #redraw: () => void;
  readonly #properties = html("section");
  readonly #lines = html("section");
  readonly #values = html("section");
  /** Brings the values of all fields up to date. */
  #updates: (() => void)[] = [];
  #built = "";

  constructor(root: HTMLElement, editor: Editor, visible: Visible, redraw: () => void) {
    this.#root = root;
    this.#editor = editor;
    this.#visible = visible;
    this.#redraw = redraw;
    const button = (label: string, kind: NewItem, hint: string) =>
      html("button", { type: "button", textContent: label, title: hint, onclick: () => {
        const added = insert(editor.model, kind);
        editor.change(added.model);
        editor.select(added.id);
      } });
    this.#root.append(
      html("section", {}, html("h2", {}, "Add"), html("div", { className: "row" },
        button("Supply", "supply", "Supply electrode with a fixed voltage"),
        button("Probe", "measure", "Measuring electrode"),
        button("Obstacle", "obstacle", "Body with another conductivity"))),
      this.#properties, this.#values, this.#lines);
  }

  refresh(): void {
    const { model, selected } = this.#editor;
    const item = find(model, selected);
    const place = !item ? model.trough.shape : isOnEdge(item) ? `edge ${item.length === "full"}` : shapeOf(item).shape;
    const kind = JSON.stringify([selected, place, item && isElectrode(item) && item.role, model.trough.shape, sides(model.trough).length, model.electrodes.map((e) => e.id)]);
    if (kind !== this.#built) {
      this.#built = kind;
      this.#updates = [];
      this.#properties.replaceChildren(...(item ? this.#itemFields(item) : this.#troughFields()));
      this.#lines.replaceChildren(...this.#lineFields());
    }
    for (const update of this.#updates) update();
    this.#showValues();
  }

  // --- Fields ---

  #number(label: string, get: (model: Model) => number | undefined, set: (model: Model, value: number | undefined) => Model, options: { unit?: string | undefined; empty?: string } = {}): HTMLElement {
    const input = html("input", { type: "text", inputMode: "decimal", placeholder: options.empty ?? "", autocomplete: "off" });
    const step = {};  // everything typed into this field is one step for undo
    input.oninput = () => {
      const text = input.value.trim().replace(",", ".").replace("−", "-");
      const value = text === "" ? undefined : Number(text);
      const valid = value === undefined ? options.empty !== undefined : Number.isFinite(value);
      input.classList.toggle("wrong", !valid);
      if (valid) this.#editor.change(set(this.#editor.model, value), step);
    };
    const update = () => {
      input.classList.remove("wrong");
      input.value = shown(get(this.#editor.model));
    };
    input.onblur = update;
    input.onkeydown = (event) => { if (event.key === "Enter") input.select(); };
    this.#updates.push(() => { if (document.activeElement !== input) update(); });
    return html("label", {}, html("span", {}, label), input, html("small", {}, options.unit ?? ""));
  }

  #choice(label: string, choices: [string, string][], get: (model: Model) => string, set: (model: Model, value: string) => Model): HTMLElement {
    const select = html("select", {}, ...choices.map(([value, text]) => html("option", { value, textContent: text })));
    select.onchange = () => this.#editor.change(set(this.#editor.model, select.value));
    this.#updates.push(() => { select.value = get(this.#editor.model); });
    return html("label", {}, html("span", {}, label), select);
  }

  #checkbox(label: string, checked: boolean, set: (checked: boolean) => void): HTMLElement {
    const input = html("input", { type: "checkbox", checked });
    input.onchange = () => set(input.checked);
    return html("label", { className: "check" }, input, html("span", {}, label));
  }

  #troughFields(): Child[] {
    const { model } = this.#editor;
    return [
      html("h2", {}, "Trough"),
      this.#choice("Shape", [["rectangle", "Rectangle"], ["polygon", "Free shape"]], (now) => now.trough.shape, (now, shape) => convertTrough(now, shape as "rectangle" | "polygon")),
      ...troughFields(model).map((field) => this.#number(field.label, field.get, (now, value) => (value === undefined ? now : field.set(now, value)))),
      ...(model.trough.shape === "polygon" ? [html("p", {}, "Drag the corners. Small dots add a corner, a double click removes one.")] : []),
    ];
  }

  #itemFields(first: Item): Child[] {
    const editor = this.#editor;
    let id = first.id;
    /** Reads from and writes to the object as it is now, not as it was when the field was built. */
    const read = <T>(get: (item: Item) => T, otherwise: T) => (model: Model) => { const item = find(model, id); return item ? get(item) : otherwise; };
    const write = <V>(set: (item: Item, value: V, model: Model) => Item) => (model: Model, value: V) => {
      const item = find(model, id);
      if (!item) return model;
      const changed = set(item, value, model);
      return changed === item ? model : replace(model, id, changed);
    };

    const name = html("input", { type: "text", value: id, autocomplete: "off", spellcheck: false });
    name.onchange = () => {
      const wanted = name.value.trim(), renamed = rename(editor.model, id, wanted);
      if (renamed === editor.model) return void (name.value = id);
      editor.selected = id = wanted;
      editor.change(renamed);
    };
    const parts: Child[] = [
      html("h2", {}, isElectrode(first) ? (first.role === "supply" ? "Supply electrode" : "Measuring electrode") : "Obstacle"),
      html("label", {}, html("span", {}, "Name"), name, html("small")),
    ];

    if (isElectrode(first)) {
      parts.push(this.#choice("Task", [["supply", "Supply"], ["measure", "Measure"]], read((item) => ("role" in item ? item.role : ""), ""), write((item, role) => (isElectrode(item) ? changeRole(item, role as Electrode["role"]) : item))));
      if (first.role === "supply") {
        parts.push(this.#number("Voltage", read((item) => ("voltage" in item ? item.voltage ?? undefined : undefined), undefined), write((item, voltage) => ("voltage" in item && voltage !== undefined ? { ...item, voltage } : item)), { unit: "V" }));
      }
    } else {
      parts.push(this.#number("Conductivity", read((item) => ("conductivity" in item ? item.conductivity : undefined), undefined), write((item, conductivity) => ("conductivity" in item && conductivity !== undefined ? { ...item, conductivity } : item)), { unit: "× water" }));
    }

    const places: [string, string][] = shapeLabels.filter(([shape]) => isElectrode(first) || shape !== "point");
    if (isElectrode(first)) places.unshift(["edge", "On the wall"]);
    parts.push(this.#choice("Shape", places, read((item) => (isOnEdge(item) ? "edge" : shapeOf(item).shape), ""), write((item, shape, model) => changeShape(model, item, shape as ShapeName | "edge"))));

    if (isOnEdge(first)) parts.push(...this.#edgeFields(read, write));
    else {
      const module = moduleOf(shapeOf(first));
      for (const field of module.fields as Field<ReturnType<typeof shapeOf>>[]) {
        parts.push(this.#number(field.label, read((item) => (isOnEdge(item) ? undefined : field.get(shapeOf(item))), undefined), write((item, value) => (value === undefined || isOnEdge(item) ? item : withShape(item, field.set(shapeOf(item), value)))), { unit: field.unit }));
      }
      if (shapeOf(first).shape === "polygon") parts.push(html("p", {}, "Drag the corners. Small dots add a corner, a double click removes one."));
    }
    parts.push(html("button", { type: "button", className: "delete", textContent: "Delete", title: "Delete key", onclick: () => editor.change(remove(editor.model, id)) }));
    return parts;
  }

  #edgeFields(read: <T>(get: (item: Item) => T, otherwise: T) => (model: Model) => T, write: <V>(set: (item: Item, value: V, model: Model) => Item) => (model: Model, value: V) => Model): Child[] {
    const { model } = this.#editor;
    const names: [string, string][] = model.trough.shape === "rectangle"
      ? sideNames.map((side) => [side, side[0]!.toUpperCase() + side.slice(1)])
      : sides(model.trough).map(({ number }) => [String(number), String(number)]);
    const change = (set: (place: EdgePlace & Electrode, value: string, now: Model) => EdgePlace & Electrode) =>
      write<string>((item, value, now) => (isOnEdge(item) ? set(item, value, now) : item));
    const parts: Child[] = [
      this.#choice("Side", names, read((item) => (isOnEdge(item) ? String(item.side) : ""), ""), change((item, side) => ({ ...item, side: model.trough.shape === "rectangle" ? (side as EdgePlace["side"]) : Number(side) }))),
      this.#choice("Extent", [["full", "Whole side"], ["part", "Part of the side"]], read((item) => (isOnEdge(item) && item.length === "full" ? "full" : "part"), ""), change((item, extent, now) => {
        if (extent === "full") return { ...item, center: 0, length: "full" };
        const side = sides(now.trough)[typeof item.side === "number" ? item.side - 1 : sideNames.indexOf(item.side)];
        return { ...item, length: Number(((side?.length ?? 1) / 2).toPrecision(6)) };
      })),
    ];
    parts.push(
      this.#number("Center", read((item) => (isOnEdge(item) && item.length !== "full" ? item.center : undefined), undefined), write((item, center) => (isOnEdge(item) && center !== undefined ? { ...item, center } : item))),
      this.#number("Length", read((item) => (isOnEdge(item) && item.length !== "full" ? item.length : undefined), undefined), write((item, length) => (isOnEdge(item) && length !== undefined ? { ...item, length } : item))));
    const item = find(model, this.#editor.selected);
    return item && isOnEdge(item) && item.length === "full" ? parts.slice(0, 2) : parts;
  }

  #lineFields(): Child[] {
    const visible = this.#visible;
    const display = (now: Model, name: "spacing" | "fieldLines", value: number | undefined): Model => {
      const { [name]: _old, ...rest } = now.display ?? {};
      return { ...now, display: value === undefined ? rest : { ...rest, [name]: value } };
    };
    return [
      html("h2", {}, "Lines"),
      this.#checkbox("Equipotential lines", visible.equipotentials, (on) => { visible.equipotentials = on; this.#redraw(); }),
      this.#number("Spacing", (now) => now.display?.spacing, (now, value) => display(now, "spacing", value), { unit: "V", empty: "automatic" }),
      this.#checkbox("Field lines", visible.fieldLines, (on) => { visible.fieldLines = on; this.#redraw(); }),
      this.#number("Number", (now) => now.display?.fieldLines, (now, value) => display(now, "fieldLines", value), { empty: "automatic" }),
      this.#choice("Voltages from", [["", "Zero of the model"], ...this.#editor.model.electrodes.map((e) => [e.id, e.id] as [string, string])], (now) => now.reference ?? "", (now, id) => {
        const { reference: _reference, ...rest } = now;
        return id ? { ...rest, reference: id } : rest;
      }),
    ];
  }

  // --- Measured values ---

  #showValues(): void {
    const { model, result, selected } = this.#editor;
    const rows = model.electrodes.map((electrode) => {
      const values = result?.electrodes.find((e) => e.id === electrode.id);
      const row = html("tr", { className: electrode.id === selected ? "selected" : "", onclick: () => this.#editor.select(electrode.id) },
        html("td", {}, electrode.id),
        html("td", {}, formatVoltage(values?.voltage, 3)),
        html("td", {}, electrode.role === "supply" && values ? values.current.toFixed(3).replace("-", "−") : ""));
      return row;
    });
    this.#values.replaceChildren(
      html("h2", {}, "Values"),
      html("table", {}, html("thead", {}, html("tr", {}, html("th", {}, "Electrode"), html("th", {}, "Voltage"), html("th", { title: "Current into the water, for conductivity 1" }, "Current"))), html("tbody", {}, ...rows)));
  }
}

