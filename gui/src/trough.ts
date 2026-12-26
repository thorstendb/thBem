// Sides of the trough and the electrodes on them. Same rules as in core/model/model.cpp: side n runs from
// corner n to corner n + 1, starting with 1; for a rectangle these are bottom, right, top and left.
import { add, between, boundingBox, clamp, closestPart, distance, isInside, middle, scale, subtract, tidy, tidyPoint } from "./geometry.ts";
import type { EdgePlace, Electrode, Model, Point, Trough } from "./types.ts";
import { sideNames } from "./types.ts";
import { cornerHandles } from "./shapes/polygon.ts";
import { closedPath, type Field, type Handle, minimumRadius } from "./shapes/shape.ts";

export function corners(trough: Trough): Point[] {
  if (trough.shape === "polygon") return trough.points;
  const { width, height, x = 0, y = 0 } = trough;
  const a = width / 2, b = height / 2;
  return [[x - a, y - b], [x + a, y - b], [x + a, y + b], [x - a, y + b]];
}

/** The longer side, to which all limits refer. */
export function sizeOf(trough: Trough): number {
  const box = boundingBox(corners(trough));
  return Math.max(box.width, box.height);
}

export const troughPath = (trough: Trough): string => closedPath(corners(trough));

export interface Side { number: number; from: Point; to: Point; length: number }

export const sides = (trough: Trough): Side[] =>
  corners(trough).map((from, i, all) => {
    const to = all[(i + 1) % all.length]!;
    return { number: i + 1, from, to, length: distance(from, to) };
  });

export function sideOf(trough: Trough, place: EdgePlace): Side | undefined {
  const number = typeof place.side === "number" ? place.side : sideNames.indexOf(place.side) + 1;
  return sides(trough)[number - 1];
}

export function nearestSide(candidates: Side[], point: Point): Side {
  const gap = (side: Side) => distance(point, between(side.from, side.to, closestPart(point, side.from, side.to)));
  return candidates.reduce((best, side) => (gap(side) < gap(best) ? side : best));
}

export function closestOnWall(trough: Trough, point: Point): Point {
  const side = nearestSide(sides(trough), point);
  return between(side.from, side.to, closestPart(point, side.from, side.to));
}

export const isInTrough = (trough: Trough, point: Point): boolean => isInside(corners(trough), point);

// --- Electrodes on a side ---

/** `center` counts to the right and upwards for a rectangle, otherwise in the running direction. */
const signOf = (trough: Trough, side: Side): number => (trough.shape === "rectangle" && side.number > 2 ? -1 : 1);

/** Both ends of an electrode in the running direction, as distances from the start of the side. */
function interval(trough: Trough, side: Side, place: EdgePlace): [number, number] {
  if (place.length === "full") return [0, side.length];
  const center = side.length / 2 + signOf(trough, side) * place.center;
  return [center - place.length / 2, center + place.length / 2];
}

export function endsOf(trough: Trough, place: EdgePlace): [Point, Point] | undefined {
  const side = sideOf(trough, place);
  if (!side) return undefined;
  const [from, to] = interval(trough, side, place);
  return [between(side.from, side.to, from / side.length), between(side.from, side.to, to / side.length)];
}

/** Puts an electrode on a side with its middle as close as possible to `point`, shortened if necessary. */
export function placeAt(trough: Trough, side: Side, point: Point, length: number | "full"): EdgePlace {
  const name = trough.shape === "rectangle" ? sideNames[side.number - 1]! : side.number;
  if (length === "full") return { place: "edge", side: name, center: 0, length };
  const shortened = Math.min(length, side.length);
  const along = closestPart(point, side.from, side.to) * side.length;
  // Rounding must not move the electrode over the end of the side, so its limit is not rounded.
  const limit = (side.length - shortened) / 2;
  const center = clamp(tidy(along - side.length / 2), -limit, limit);
  return { place: "edge", side: name, center: signOf(trough, side) * center + 0, length: shortened };
}

export function moveOnEdge(trough: Trough, place: EdgePlace, by: Point): EdgePlace {
  const ends = endsOf(trough, place);
  if (!ends) return place;
  const target = add(middle(...ends), by);
  return placeAt(trough, nearestSide(sides(trough), target), target, place.length);
}

/** Dragging one end leaves the other one where it is. */
export function edgeHandles(trough: Trough, place: EdgePlace): Handle<EdgePlace>[] {
  const side = sideOf(trough, place), ends = endsOf(trough, place);
  if (!side || !ends) return [];
  const [from, to] = interval(trough, side, place);
  const change = (low: number, high: number) => placeAt(trough, side, between(side.from, side.to, (low + high) / 2 / side.length), tidy(high - low));
  const along = (point: Point) => closestPart(point, side.from, side.to) * side.length;
  return [
    { at: ends[0], hint: "Length", drag: (point, size) => change(clamp(along(point), 0, to - minimumRadius * size), to) },
    { at: ends[1], hint: "Length", drag: (point, size) => change(from, clamp(along(point), from + minimumRadius * size, side.length)) },
  ];
}

// --- Changing the trough ---

/** Points on the wall are treated like electrodes without a length, so that they stay on it. */
function pointOnWall(trough: Trough, electrode: Electrode): EdgePlace | undefined {
  if (electrode.place !== "free" || electrode.shape !== "point") return undefined;
  const point: Point = [electrode.x, electrode.y];
  if (distance(point, closestOnWall(trough, point)) > 1e-5 * sizeOf(trough)) return undefined;
  return placeAt(trough, nearestSide(sides(trough), point), point, 0);
}

/** Calls `move` for everything that sits on the wall and puts it where the answer says. */
function moveOnWall(model: Model, trough: Trough, move: (place: EdgePlace) => EdgePlace): Model {
  const electrodes = model.electrodes.map((electrode) => {
    if (electrode.place === "edge") return { ...electrode, ...move(electrode) };
    const place = pointOnWall(model.trough, electrode), ends = place && endsOf(trough, move(place));
    return ends ? { ...electrode, x: ends[0][0], y: ends[0][1] } : electrode;
  });
  return { ...model, trough, electrodes };
}

/**
 * Puts another trough into the model. The electrodes on its sides follow: `candidates` names the new sides
 * for the number of an old one, the electrode goes to the closest of them.
 */
function replaceTrough(model: Model, trough: Trough, candidates: (side: number) => number[]): Model {
  const all = sides(trough);
  return moveOnWall(model, trough, (place) => {
    const old = sideOf(model.trough, place), ends = endsOf(model.trough, place);
    if (!old || !ends) return place;
    const possible = candidates(old.number).flatMap((number) => all[number - 1] ?? []);
    if (!possible.length) return place;
    const center = middle(...ends);
    return placeAt(trough, nearestSide(possible, center), center, place.length);
  });
}

/** Corners were moved, but none added or removed: electrodes keep their distance from the middle of the side. */
export function reshape(model: Model, trough: Trough): Model {
  return moveOnWall(model, trough, (place) => {
    const side = sideOf(trough, place);
    if (!side || place.length === "full") return place;
    const center = side.length / 2 + signOf(trough, side) * place.center;
    return placeAt(trough, side, between(side.from, side.to, center / side.length), place.length);
  });
}

export function convertTrough(model: Model, shape: Trough["shape"]): Model {
  if (shape === model.trough.shape) return model;
  if (shape === "polygon") return replaceTrough(model, { shape, points: corners(model.trough).map(tidyPoint) }, (side) => [side]);
  const { center: [x, y], width, height } = boundingBox(corners(model.trough));
  return replaceTrough(model, { shape, width: tidy(width), height: tidy(height), x: tidy(x), y: tidy(y) }, () => [1, 2, 3, 4]);
}

/** The new points differ from the old ones by one corner more, one less or a moved one. */
function changeCorners(model: Model, points: Point[]): Model {
  const old = corners(model.trough), trough: Trough = { shape: "polygon", points };
  if (points.length === old.length) return reshape(model, trough);
  const first = points.findIndex((point, i) => point !== old[i]);
  const changed = first < 0 ? points.length : first;  // index of the new corner or of the removed one
  if (points.length > old.length) return replaceTrough(model, trough, (side) => (side < changed ? [side] : side === changed ? [side, side + 1] : [side + 1]));
  // The sides before and after the removed corner become one. Without corner 1 all numbers move on.
  const last = points.length;
  if (changed === 0) return replaceTrough(model, trough, (side) => [side === 1 ? last : side - 1]);
  return replaceTrough(model, trough, (side) => [side <= changed ? side : side - 1]);
}

export function troughHandles(model: Model): Handle<Model>[] {
  const trough = model.trough;
  if (trough.shape === "polygon") return cornerHandles(trough.points, (points) => changeCorners(model, points));
  // The middle stays where it is, so that the coordinates of everything else keep their meaning.
  const center: Point = [trough.x ?? 0, trough.y ?? 0];
  const all = corners(trough);
  const resize = (to: Point, horizontal: boolean, vertical: boolean) => {
    const [x, y] = subtract(to, center);
    const smallest = sizeOf(trough) / 50;
    const width = horizontal ? tidy(Math.max(2 * Math.abs(x), smallest)) : trough.width;
    const height = vertical ? tidy(Math.max(2 * Math.abs(y), smallest)) : trough.height;
    return reshape(model, { ...trough, width, height });
  };
  return [
    ...all.map((at): Handle<Model> => ({ at, hint: "Width and height", drag: (to) => resize(to, true, true) })),
    ...all.map((at, i): Handle<Model> => ({
      at: scale(add(at, all[(i + 1) % 4]!), 0.5),
      hint: i % 2 ? "Width" : "Height",
      drag: (to) => resize(to, i % 2 === 1, i % 2 === 0),
    })),
  ];
}

/** Input fields; a free shape has none. */
export function troughFields(model: Model): Field<Model>[] {
  if (model.trough.shape === "polygon") return [];
  const field = (label: string, name: "width" | "height"): Field<Model> => ({
    label,
    get: ({ trough }) => (trough.shape === "rectangle" ? trough[name] : 0),
    set: (now, value) => (now.trough.shape === "rectangle" && value > 0 ? reshape(now, { ...now.trough, [name]: value }) : now),
  });
  return [field("Width", "width"), field("Height", "height")];
}
