// The panel of the magnetic field: input fields for the selected object, new objects, lines and measured
// values. It is only built again if other fields are needed; otherwise the values are updated.
import type { Editor } from "../editor.ts";
import { type Child, Fields, html, ItemFields, newObjects, shapeChoices, valueTable } from "../fields.ts";
import type { MagnetModel, MagnetResult, ShapeName } from "../types.ts";
import { formatDirection, formatField, type Visible } from "./drawing.ts";
import { changeShape, find, insert, isIron, isMagnet, isWire, type Item, magnetsKind, type NewItem, shapeOf, windowFields, withShape } from "./edit.ts";

export class Panel {
  readonly #editor: Editor<MagnetModel, MagnetResult>;
  readonly #fields: Fields<MagnetModel, MagnetResult>;
  readonly #properties = html("section");
  readonly #values = html("section");
  #built: string | null = null;

  constructor(root: HTMLElement, editor: Editor<MagnetModel, MagnetResult>, visible: Visible, redraw: () => void) {
    this.#editor = editor;
    this.#fields = new Fields(editor);
    // The fields for the lines are always the same, so they are updated on their own.
    const lines = this.#lineFields = new Fields(editor);
    root.append(newObjects<MagnetModel, MagnetResult, NewItem>(editor, insert, [
      ["Magnet", "magnet", "Permanent magnet"],
      ["Iron", "iron", "Body that attracts field lines, or repels them as a superconductor"],
      ["Wire", "wire", "Wire with a current, seen from its end"],
      ["Probe", "probe", "Measures strength and direction of the field"],
    ]), this.#properties, this.#values, html("section", {},
      html("h2", {}, "Lines"),
      lines.checkbox("Field lines", visible.fieldLines, (on) => { visible.fieldLines = on; redraw(); }),
      lines.number("Number", (now) => now.display?.lines, ({ display: _display, ...rest }, value) => (value === undefined ? rest : { ...rest, display: { lines: value } }), { empty: "automatic" })));
  }
  readonly #lineFields: Fields<MagnetModel, MagnetResult>;

  refresh(): void {
    const item = find(this.#editor.model, this.#editor.selected);
    const needed = item ? JSON.stringify([item.id, shapeOf(item).shape]) : "";
    if (needed !== this.#built) {
      this.#built = needed;
      this.#fields.clear();
      this.#properties.replaceChildren(...(item ? this.#itemFields(item) : [html("h2", {}, "Window"), ...this.#fields.all(windowFields)]));
    }
    this.#fields.update();
    this.#lineFields.update();
    this.#showValues();
  }

  #itemFields(first: Item): Child[] {
    const fields = new ItemFields(this.#fields, magnetsKind, first.id);
    const shape = fields.shape(shapeOf(first), shapeOf, withShape);
    const shapes = () => fields.choice("Shape", shapeChoices.filter(([name]) => name !== "point"), (item) => shapeOf(item).shape, (item, name, model) => changeShape(model, item, name as ShapeName));
    const parts: Child[] = [];
    if (isMagnet(first)) {
      parts.push(fields.number("Remanence", (item) => (isMagnet(item) ? item.remanence : undefined), (item, remanence) => (isMagnet(item) ? { ...item, remanence } : item), "T"));
      if (first.shape !== "arc") parts.push(fields.number("Direction", (item) => (isMagnet(item) ? item.direction ?? 0 : undefined), (item, direction) => (isMagnet(item) && item.shape !== "arc" ? { ...item, direction } : item), "°"));
      parts.push(shapes());
    } else if (isIron(first)) {
      parts.push(fields.number("Permeability", (item) => (isIron(item) ? item.permeability : undefined), (item, permeability) => (isIron(item) ? { ...item, permeability } : item), "× air"), shapes());
    } else if (isWire(first)) {
      parts.push(fields.number("Current", (item) => (isWire(item) ? item.current : undefined), (item, current) => (isWire(item) ? { ...item, current } : item), "A"));
    }
    const heading = isMagnet(first) ? "Magnet" : isIron(first) ? "Iron" : isWire(first) ? "Wire" : "Probe";
    return [html("h2", {}, heading), fields.name(), ...parts, ...shape, fields.removal()];
  }

  #showValues(): void {
    const { model, result } = this.#editor;
    this.#values.replaceChildren(...valueTable(this.#editor, [["Probe"], ["Field"], ["Direction", "Counterclockwise from the right"]], model.probes.map(({ id }) => {
      const value = result?.probes.find((probe) => probe.id === id);
      return [id, formatField(value?.strength), formatDirection(value?.direction)];
    })));
  }
}
