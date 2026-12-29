// Everything that can be done to the model of the magnetic field. Each function returns a new model and
// leaves the old one as it is.
import { add, angleOf, boundingBox, clamp, direction, dot, scale, subtract, tidy, tidyAngle } from "../geometry.ts";
import { freeSpot, type Kind, newId } from "../kind.ts";
import { rectangleCorners, rectangleHandles } from "../rectangle.ts";
import { sweep } from "../shapes/arc.ts";
import { convert, moduleOf, shapes } from "../shapes/index.ts";
import type { Field, Handle } from "../shapes/shape.ts";
import type { BodyShape, FieldProbe, Iron, Magnet, MagnetModel, Point, Shape, ShapeName, Wire } from "../types.ts";

export type Item = Magnet | Iron | Wire | FieldProbe;

export const isMagnet = (item: Item): item is Magnet => "remanence" in item;
export const isIron = (item: Item): item is Iron => "permeability" in item;
export const isWire = (item: Item): item is Wire => "current" in item;

const itemsOf = (model: MagnetModel): Item[] => [...model.magnets, ...model.obstacles, ...model.wires, ...model.probes];
export const find = (model: MagnetModel, id: string | null): Item | undefined => itemsOf(model).find((item) => item.id === id);

/** The shape alone. Wires are circles, probes are points. */
export function shapeOf(item: Magnet | Iron): BodyShape;
export function shapeOf(item: Item): Shape;
export function shapeOf(item: Item): Shape {
  if (isWire(item)) return { shape: "circle", x: item.x, y: item.y, radius: item.radius };
  if (!isMagnet(item) && !isIron(item)) return { shape: "point", x: item.x, y: item.y };
  const { id: _id, remanence: _remanence, direction: _direction, permeability: _permeability, ...shape } = item as unknown as Record<string, unknown>;
  return shape as unknown as BodyShape;
}

export function withShape(item: Item, shape: Shape): Item {
  if (isWire(item)) return shape.shape === "circle" ? { ...item, x: shape.x, y: shape.y, radius: shape.radius } : item;
  if (shape.shape === "point") return isMagnet(item) || isIron(item) ? item : { id: item.id, x: shape.x, y: shape.y };
  if (isIron(item)) return { id: item.id, ...shape, permeability: item.permeability };
  if (!isMagnet(item)) return item;
  return { id: item.id, ...shape, remanence: item.remanence, ...(shape.shape !== "arc" && { direction: item.direction ?? 0 }) };
}

/** Every list, with `change` applied to it */
const inLists = (model: MagnetModel, change: <I extends Item>(list: I[]) => I[]): MagnetModel =>
  ({ ...model, magnets: change(model.magnets), obstacles: change(model.obstacles), wires: change(model.wires), probes: change(model.probes) });

/** `item` is of the same kind as the object it replaces. */
export const replace = (model: MagnetModel, id: string, item: Item): MagnetModel =>
  inLists(model, <I extends Item>(list: I[]) => list.map((old) => (old.id === id ? (item as I) : old)));

export const remove = (model: MagnetModel, id: string): MagnetModel => inLists(model, (list) => list.filter((item) => item.id !== id));

export function rename(model: MagnetModel, id: string, name: string): MagnetModel {
  const item = find(model, id);
  return !item || !name || find(model, name) ? model : replace(model, id, { ...item, id: name });
}

const cornersOf = (model: MagnetModel): Point[] => rectangleCorners(model.window);
const sizeOf = (model: MagnetModel): number => Math.max(model.window.width, model.window.height);

// --- New objects ---

export type NewItem = "magnet" | "iron" | "wire" | "probe";

export function insert(model: MagnetModel, kind: NewItem): { model: MagnetModel; id: string } {
  const items = itemsOf(model), size = sizeOf(model);
  const { at, space } = freeSpot(cornersOf(model), items.map((item) => moduleOf(shapeOf(item)).outline(shapeOf(item))));
  const id = newId(items, kind), [x, y] = at;
  switch (kind) {
    case "magnet": {
      const width = Math.min(size / 5, space * 1.6);
      return { id, model: { ...model, magnets: [...model.magnets, { id, ...shapes.rectangle.create(at, width, width / 3), remanence: 1.2, direction: 0 }] } };
    }
    case "iron": {
      const width = Math.min(size / 14, space / 2);
      return { id, model: { ...model, obstacles: [...model.obstacles, { id, ...shapes.rectangle.create(at, width, width * 3), permeability: 1000 }] } };
    }
    case "wire": return { id, model: { ...model, wires: [...model.wires, { id, x, y, radius: tidy(Math.min(size / 60, space / 2)), current: 500 }] } };
    case "probe": return { id, model: { ...model, probes: [...model.probes, { id, x, y }] } };
  }
}

// --- Direction of the magnetization ---

const angleOfShape = (shape: Shape): number => ("angle" in shape ? shape.angle ?? 0 : 0);

/** The angle between -180 and 180 degrees that means the same */
export const plainAngle = (angle: number): number => { const plain = tidyAngle(angle - 360 * Math.round(angle / 360)); return plain === -180 ? 180 : plain; };

/** From S to N in degrees, as it is seen on the screen; for an arc in its middle */
export function polesOf(magnet: Magnet): number {
  if (magnet.shape !== "arc") return plainAngle(angleOfShape(shapeOf(magnet)) + (magnet.direction ?? 0));
  return plainAngle(magnet.start + sweep(magnet) / 2 + 90);
}

/** Turns the poles and leaves the shape as it is. */
export function withPoles(magnet: Magnet, angle: number): Magnet {
  return magnet.shape === "arc" ? magnet : { ...magnet, direction: plainAngle(angle - angleOfShape(shapeOf(magnet))) };
}

/** The poles still point to where they were. */
export function changeShape(model: MagnetModel, item: Item, name: ShapeName): Item {
  if ((!isMagnet(item) && !isIron(item)) || name === "point") return item;
  const changed = withShape(item, convert(shapeOf(item), name, sizeOf(model) / 10));
  return isMagnet(item) && isMagnet(changed) && item.shape !== name ? withPoles(changed, polesOf(item)) : changed;
}

/** Shapes without an angle have a mark outside of them that turns the poles. */
function polesHandle(magnet: Magnet, size: number): Handle<Magnet> | undefined {
  if (magnet.shape !== "circle" && magnet.shape !== "polygon") return undefined;
  const shape = shapeOf(magnet), along = direction(polesOf(magnet));
  const outline = moduleOf(shape).outline(shape), center = moduleOf(shape).center(shape);
  const extent = magnet.shape === "circle" ? magnet.radius : Math.max(...outline.map((p) => dot(subtract(p, center), along)));
  return { at: add(center, scale(along, extent + size / 25)), hint: "Direction", drag: (to) => withPoles(magnet, angleOf(subtract(to, center))) };
}

// --- Dragging ---

export function moveItem(model: MagnetModel, id: string, by: Point): MagnetModel {
  const item = find(model, id);
  if (!item) return model;
  let shape = moduleOf(shapeOf(item)).move(shapeOf(item), by);
  if (shape.shape === "point") {  // probes stay in the window
    const { center: [x, y], width, height } = boundingBox(cornersOf(model));
    shape = { shape: "point", x: clamp(shape.x, x - width / 2, x + width / 2), y: clamp(shape.y, y - height / 2, y + height / 2) };
  }
  return replace(model, id, withShape(item, shape));
}

const resize = (model: MagnetModel, size: { width?: number; height?: number }): MagnetModel => ({ ...model, window: { ...model.window, ...size } });

export function handlesOf(model: MagnetModel, id: string | null): Handle<MagnetModel>[] {
  const item = find(model, id);
  if (!item) return rectangleHandles(model.window, (size) => resize(model, size));
  const wrap = <S>(handle: Handle<S>, apply: (value: S) => Item): Handle<MagnetModel> => ({
    ...handle,
    drag: (to, size) => replace(model, item.id, apply(handle.drag(to, size))),
    remove: handle.remove && (() => replace(model, item.id, apply(handle.remove!()))),
  });
  const shape = shapeOf(item), poles = isMagnet(item) && polesHandle(item, sizeOf(model));
  const handles = moduleOf(shape).handles(shape).map((handle) => wrap(handle, (changed) => withShape(item, changed)));
  return poles ? [wrap(poles, (changed) => changed), ...handles] : handles;
}

/** Input fields for the size of the window. Its middle stays where it is. */
export const windowFields: Field<MagnetModel>[] = (["width", "height"] as const).map((name) => ({
  label: name === "width" ? "Width" : "Height",
  get: ({ window }) => window[name],
  set: (model, value) => (value > 0 ? resize(model, { [name]: value }) : model),
}));

export const magnetsKind: Kind<MagnetModel, Item> = { find, replace, remove, rename, moveItem, handlesOf, frame: cornersOf };
