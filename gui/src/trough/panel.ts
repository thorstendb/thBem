// The panel of the trough: input fields for the selected object, new objects, lines and measured values.
// It is only built again if other fields are needed; otherwise the values in the fields are updated.
import { formatNumber } from "../canvas.ts";
import type { Editor } from "../editor.ts";
import { type Child, cornerHint, Fields, html, ItemFields, newObjects, shapeChoices, valueTable } from "../fields.ts";
import type { Electrode, Model, Result, ShapeName } from "../types.ts";
import { sideNames } from "../types.ts";
import { formatVoltage, type Visible } from "./drawing.ts";
import { changeRole, changeShape, find, insert, isElectrode, isOnEdge, type Item, type NewItem, shapeOf, troughKind, withShape } from "./edit.ts";
import { convertTrough, sideOf, sides, troughFields } from "./trough.ts";

export class Panel {
  readonly #editor: Editor<Model, Result>;
  readonly #visible: Visible;
  readonly #redraw: () => void;
  readonly #fields: Fields<Model, Result>;
  readonly #properties = html("section");
  readonly #lines = html("section");
  readonly #values = html("section");
  #built = "";

  constructor(root: HTMLElement, editor: Editor<Model, Result>, visible: Visible, redraw: () => void) {
    this.#editor = editor;
    this.#visible = visible;
    this.#redraw = redraw;
    this.#fields = new Fields(editor);
    root.append(newObjects<Model, Result, NewItem>(editor, insert, [
      ["Supply", "supply", "Supply electrode with a fixed voltage"],
      ["Probe", "measure", "Measuring electrode"],
      ["Obstacle", "obstacle", "Body with another conductivity"],
    ]), this.#properties, this.#values, this.#lines);
  }

  refresh(): void {
    const { model, selected } = this.#editor;
    const item = find(model, selected);
    const place = !item ? model.trough.shape : isOnEdge(item) ? `edge ${item.length === "full"}` : shapeOf(item).shape;
    const needed = JSON.stringify([selected, place, item && isElectrode(item) && item.role, model.trough.shape, sides(model.trough).length, model.electrodes.map((e) => e.id)]);
    if (needed !== this.#built) {
      this.#built = needed;
      this.#fields.clear();
      this.#properties.replaceChildren(...(item ? this.#itemFields(item) : this.#troughFields()));
      this.#lines.replaceChildren(...this.#lineFields());
    }
    this.#fields.update();
    this.#showValues();
  }

  #troughFields(): Child[] {
    const { model } = this.#editor;
    return [
      html("h2", {}, "Trough"),
      this.#fields.choice("Shape", [["rectangle", "Rectangle"], ["polygon", "Free shape"]], (now) => now.trough.shape, (now, shape) => convertTrough(now, shape as "rectangle" | "polygon")),
      ...this.#fields.all(troughFields(model)),
      ...(model.trough.shape === "polygon" ? [cornerHint()] : []),
    ];
  }

  #itemFields(first: Item): Child[] {
    const fields = new ItemFields(this.#fields, troughKind, first.id);
    const parts: Child[] = [
      html("h2", {}, isElectrode(first) ? (first.role === "supply" ? "Supply electrode" : "Measuring electrode") : "Obstacle"),
      fields.name(),
    ];
    if (isElectrode(first)) {
      parts.push(fields.choice("Task", [["supply", "Supply"], ["measure", "Measure"]], (item) => ("role" in item ? item.role : ""), (item, role) => (isElectrode(item) ? changeRole(item, role as Electrode["role"]) : item)));
      if (first.role === "supply") parts.push(fields.number("Voltage", (item) => ("voltage" in item ? item.voltage ?? undefined : undefined), (item, voltage) => ("voltage" in item ? { ...item, voltage } : item), "V"));
    } else {
      parts.push(fields.number("Conductivity", (item) => ("conductivity" in item ? item.conductivity : undefined), (item, conductivity) => ("conductivity" in item ? { ...item, conductivity } : item), "× water"));
    }

    const places: [string, string][] = shapeChoices.filter(([shape]) => isElectrode(first) || shape !== "point");
    if (isElectrode(first)) places.unshift(["edge", "On the wall"]);
    parts.push(fields.choice("Shape", places, (item) => (isOnEdge(item) ? "edge" : shapeOf(item).shape), (item, shape, model) => changeShape(model, item, shape as ShapeName | "edge")));

    if (isOnEdge(first)) parts.push(...this.#edgeFields(fields, first.length === "full"));
    else parts.push(...fields.shape(shapeOf(first), (item) => (isOnEdge(item) ? undefined : shapeOf(item)), withShape));
    return [...parts, fields.removal()];
  }

  #edgeFields(fields: ItemFields<Model, Result, Item>, full: boolean): Child[] {
    const { trough } = this.#editor.model;
    const names: [string, string][] = trough.shape === "rectangle"
      ? sideNames.map((side) => [side, side[0]!.toUpperCase() + side.slice(1)])
      : sides(trough).map(({ number }) => [String(number), String(number)]);
    const parts: Child[] = [
      fields.choice("Side", names, (item) => (isOnEdge(item) ? String(item.side) : ""), (item, name) => {
        const side = sideNames.find((known) => known === name) ?? Number(name);
        return isOnEdge(item) ? { ...item, side } : item;
      }),
      fields.choice("Extent", [["full", "Whole side"], ["part", "Part of the side"]], (item) => (isOnEdge(item) && item.length === "full" ? "full" : "part"), (item, extent, now) => {
        if (!isOnEdge(item)) return item;
        if (extent === "full") return { ...item, center: 0, length: "full" };
        return { ...item, length: Number(((sideOf(now.trough, item)?.length ?? 1) / 2).toPrecision(6)) };
      }),
    ];
    if (full) return parts;
    return [
      ...parts,
      fields.number("Center", (item) => (isOnEdge(item) && item.length !== "full" ? item.center : undefined), (item, center) => (isOnEdge(item) ? { ...item, center } : item)),
      fields.number("Length", (item) => (isOnEdge(item) && item.length !== "full" ? item.length : undefined), (item, length) => (isOnEdge(item) ? { ...item, length } : item)),
    ];
  }

  #lineFields(): Child[] {
    const visible = this.#visible, fields = this.#fields;
    const display = (now: Model, name: "spacing" | "fieldLines", value: number | undefined): Model => {
      const { [name]: _old, ...rest } = now.display ?? {};
      return { ...now, display: value === undefined ? rest : { ...rest, [name]: value } };
    };
    return [
      html("h2", {}, "Lines"),
      fields.checkbox("Equipotential lines", visible.equipotentials, (on) => { visible.equipotentials = on; this.#redraw(); }),
      fields.number("Spacing", (now) => now.display?.spacing, (now, value) => display(now, "spacing", value), { unit: "V", empty: "automatic" }),
      fields.checkbox("Field lines", visible.fieldLines, (on) => { visible.fieldLines = on; this.#redraw(); }),
      fields.number("Number", (now) => now.display?.fieldLines, (now, value) => display(now, "fieldLines", value), { empty: "automatic" }),
      fields.choice("Voltages from", [["", "Zero of the model"], ...this.#editor.model.electrodes.map((e) => [e.id, e.id] as [string, string])], (now) => now.reference ?? "", (now, id) => {
        const { reference: _reference, ...rest } = now;
        return id ? { ...rest, reference: id } : rest;
      }),
    ];
  }

  #showValues(): void {
    const { model, result } = this.#editor;
    this.#values.replaceChildren(...valueTable(this.#editor, [["Electrode"], ["Voltage"], ["Current", "Current into the water, for conductivity 1"]], model.electrodes.map((electrode) => {
      const values = result?.electrodes.find((e) => e.id === electrode.id);
      return [electrode.id, formatVoltage(values?.voltage, 3), electrode.role === "supply" && values ? formatNumber(values.current, 3) : ""];
    })));
  }
}
