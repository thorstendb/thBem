// Everything that can be done to a model. Each function returns a new model and leaves the old one as it is.
import { add, between, boundingBox, closestPart, distance, dot, isInside, middle, scale, subtract, tidy, tidyPoint } from "./geometry.ts";
import type { EdgePlace, Electrode, FreePlace, Model, Obstacle, Point, Shape, ShapeName } from "./types.ts";
import { closestOnWall, corners, edgeHandles, endsOf, isInTrough, moveOnEdge, nearestSide, placeAt, type Side, sideOf, sides, sizeOf, troughHandles } from "./trough.ts";
import { convert, moduleOf, shapes } from "./shapes/index.ts";
import type { Handle } from "./shapes/shape.ts";

export type Item = Electrode | Obstacle;

export const isElectrode = (item: Item): item is Electrode => "role" in item;
export const isOnEdge = (item: Item): item is Electrode & EdgePlace => "place" in item && item.place === "edge";
export const find = (model: Model, id: string | null): Item | undefined => [...model.electrodes, ...model.obstacles].find((item) => item.id === id);

/** The shape alone, without id, voltage and so on. */
export function shapeOf(item: (Electrode & FreePlace) | Obstacle): Shape {
  const { id: _id, role: _role, voltage: _voltage, place: _place, conductivity: _conductivity, ...shape } = item as unknown as Record<string, unknown>;
  return shape as unknown as Shape;
}
const roleOf = (electrode: Electrode) => (electrode.role === "supply" ? { role: electrode.role, voltage: electrode.voltage } : { role: electrode.role });

/** The same electrode in another place. */
const placed = (electrode: Electrode, place: EdgePlace | FreePlace): Electrode => ({ id: electrode.id, ...roleOf(electrode), ...place });
export function withShape(item: Item, shape: Shape): Item {
  return isElectrode(item) ? placed(item, { place: "free", ...shape }) : { id: item.id, ...shape, conductivity: item.conductivity };
}

export function replace(model: Model, id: string, item: Item): Model {
  if (isElectrode(item)) return { ...model, electrodes: model.electrodes.map((old) => (old.id === id ? item : old)) };
  return { ...model, obstacles: model.obstacles.map((old) => (old.id === id ? item : old)) };
}

export function remove(model: Model, id: string): Model {
  const { reference, ...rest } = model;
  return {
    ...rest,
    electrodes: model.electrodes.filter((item) => item.id !== id),
    obstacles: model.obstacles.filter((item) => item.id !== id),
    ...(reference !== undefined && reference !== id && { reference }),
  };
}

export function rename(model: Model, id: string, name: string): Model {
  const item = find(model, id);
  if (!item || !name || find(model, name)) return model;
  return { ...replace(model, id, { ...item, id: name }), ...(model.reference === id && { reference: name }) };
}

// --- New objects ---

function newId(model: Model, name: string): string {
  let number = 1;
  while (find(model, name + number)) ++number;
  return name + number;
}

/** The point with the most space around it, and how much that is. */
function freeSpot(model: Model): { at: Point; space: number } {
  const wall = corners(model.trough);
  const outlines = [...model.electrodes, ...model.obstacles].flatMap((item) => (isOnEdge(item) ? [] : [moduleOf(shapeOf(item)).outline(shapeOf(item))]));
  const gap = (point: Point, line: Point[]) =>
    Math.min(...line.map((a, i) => { const b = line[(i + 1) % line.length]!; return distance(point, between(a, b, closestPart(point, a, b))); }));
  const { center, width, height } = boundingBox(wall);
  let best = { at: center, space: 0 };
  const steps = 20;
  for (let i = -steps + 1; i < steps; ++i) {
    for (let j = -steps + 1; j < steps; ++j) {
      const at = tidyPoint(add(center, [(i * width) / 2 / steps, (j * height) / 2 / steps]));
      if (!isInside(wall, at) || outlines.some((outline) => outline.length > 2 && isInside(outline, at))) continue;
      const space = Math.min(...[wall, ...outlines].map((line) => gap(at, line)));
      if (space > best.space * 1.001) best = { at, space };
    }
  }
  return best;
}

export type NewItem = "supply" | "measure" | "obstacle";

export function insert(model: Model, kind: NewItem): { model: Model; id: string } {
  const { at, space } = freeSpot(model);
  const width = tidy(Math.min(sizeOf(model.trough) / 8, space));
  if (kind === "obstacle") {
    const id = newId(model, "obstacle");
    return { id, model: { ...model, obstacles: [...model.obstacles, { id, ...shapes.circle.create(at, width, width), conductivity: 0 }] } };
  }
  const id = newId(model, kind === "supply" ? "supply" : "probe");
  const electrode: Electrode = kind === "supply"
    ? { id, role: "supply", voltage: 0, place: "free", ...shapes.circle.create(at, width / 2, width / 2) }
    : { id, role: "measure", place: "free", ...shapes.point.create(at, 0, 0) };
  return { id, model: { ...model, electrodes: [...model.electrodes, electrode] } };
}

// --- Changing the kind of an object ---

export function changeRole(electrode: Electrode, role: Electrode["role"]): Electrode {
  const { role: _role, ...rest } = electrode;
  if (role === "supply") return { ...rest, role, voltage: 0 } as Electrode;
  const { voltage: _voltage, ...place } = rest as Record<string, unknown>;
  return { ...place, role } as Electrode;
}

export function changeShape(model: Model, item: Item, name: ShapeName | "edge"): Item {
  const size = sizeOf(model.trough);
  if (name === "edge") {
    if (!isElectrode(item) || item.place === "edge") return item;
    return placed(item, snapToEdge(model, shapeOf(item), true)!);
  }
  if (!isOnEdge(item)) return withShape(item, convert(shapeOf(item), name, size / 10));
  // From the wall into the water, as long as before and next to the old place.
  const side = sideOf(model.trough, item), ends = endsOf(model.trough, item);
  if (!side || !ends) return item;
  const along = scale(subtract(side.to, side.from), 1 / side.length);
  const width = Math.min(item.length === "full" ? side.length / 2 : item.length, size / 5);
  const at = tidyPoint(add(middle(...ends), scale([-along[1], along[0]], width / 2 + size / 20)));
  return withShape(item, shapes[name].create(at, width, width));
}

// --- Dragging ---

/**
 * The place on the wall for an electrode that touches it or lies beyond it, otherwise undefined.
 * With `always` it is the closest place.
 */
function snapToEdge(model: Model, shape: Shape, always = false): EdgePlace | undefined {
  const trough = model.trough, size = sizeOf(trough);
  const outline = moduleOf(shape).outline(shape);
  const all = sides(trough);
  // How far each corner is inside of the trough. The one that sticks out most decides on the side.
  let nearest: { side: Side; depth: number } | undefined;
  for (const point of outline) {
    const side = nearestSide(all, point);
    const depth = distance(point, closestOnWall(trough, point)) * (isInTrough(trough, point) ? 1 : -1);
    if (!nearest || depth < nearest.depth) nearest = { side, depth };
  }
  if (!nearest || (!always && nearest.depth > size / 500)) return undefined;
  const { from, to, length } = nearest.side;
  const along = outline.map((point) => dot(subtract(point, from), subtract(to, from)) / length);
  const extent = Math.max(...along) - Math.min(...along);
  return placeAt(trough, nearest.side, moduleOf(shape).center(shape), tidy(Math.max(extent, size / 20)));
}

/** `reach` is the distance from which probes jump to the wall. */
export function moveItem(model: Model, id: string, by: Point, reach: number): Model {
  const item = find(model, id);
  if (!item) return model;
  if (isOnEdge(item)) return replace(model, id, placed(item, moveOnEdge(model.trough, item, by)));
  const old = shapeOf(item);
  const shape = moduleOf(old).move(old, by);
  if (!isElectrode(item)) return replace(model, id, withShape(item, shape));
  if (item.role === "measure" && shape.shape === "point") {
    const at: Point = [shape.x, shape.y], onWall = closestOnWall(model.trough, at);
    const [x, y] = !isInTrough(model.trough, at) || distance(at, onWall) < reach ? onWall : at;
    return replace(model, id, withShape(item, { shape: "point", x, y }));
  }
  const place = snapToEdge(model, shape);
  return replace(model, id, place ? placed(item, place) : withShape(item, shape));
}

/** Marks of the selected object, or of the trough if nothing is selected. Dragging one gives a new model. */
export function handlesOf(model: Model, id: string | null): Handle<Model>[] {
  const item = find(model, id);
  if (!item) return troughHandles(model);
  const wrap = <S>(handle: Handle<S>, apply: (value: S) => Item): Handle<Model> => ({
    ...handle,
    drag: (to, size) => replace(model, item.id, apply(handle.drag(to, size))),
    remove: handle.remove && (() => replace(model, item.id, apply(handle.remove!()))),
  });
  if (isOnEdge(item)) return edgeHandles(model.trough, item).map((handle) => wrap(handle, (place) => placed(item, place)));
  const shape = shapeOf(item);
  return moduleOf(shape).handles(shape).map((handle) => wrap(handle, (changed) => withShape(item, changed)));
}
