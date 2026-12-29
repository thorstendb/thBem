// The JSON format of models, results and errors. It is described a second time in app/json_format.cpp and
// app/magnet_json.cpp. Meaning of all fields: sections "Dateiformat", "Ergebnis" and "Dateiformat im
// Magnetfeld" of the specification.

export type Point = [x: number, y: number];

export interface PointShape { shape: "point"; x: number; y: number }
export interface CircleShape { shape: "circle"; x: number; y: number; radius: number }
export interface RodShape { shape: "rod"; x: number; y: number; length: number; thickness: number; angle?: number }
export interface RectangleShape { shape: "rectangle"; x: number; y: number; width: number; height: number; angle?: number }
export interface ArcShape { shape: "arc"; x: number; y: number; radius: number; thickness: number; start: number; end: number }
export interface PolygonShape { shape: "polygon"; points: Point[] }
export type Shape = PointShape | CircleShape | RodShape | RectangleShape | ArcShape | PolygonShape;
export type ShapeName = Shape["shape"];

// --- Trough ---

export interface RectangleTrough { shape: "rectangle"; width: number; height: number; x?: number; y?: number }
export interface PolygonTrough { shape: "polygon"; points: Point[] }
export type Trough = RectangleTrough | PolygonTrough;

export const sideNames = ["bottom", "right", "top", "left"] as const;
export type SideName = (typeof sideNames)[number];

export interface EdgePlace { place: "edge"; side: SideName | number; center: number; length: number | "full" }
export type FreePlace = { place: "free" } & Shape;
export type Role = { role: "supply"; voltage: number | null } | { role: "measure" };
export type Electrode = { id: string } & Role & (EdgePlace | FreePlace);
export type Obstacle = { id: string; conductivity: number } & Shape;

export interface Display { spacing?: number; fieldLines?: number }

export interface Model {
  version: 1;
  trough: Trough;
  electrodes: Electrode[];
  obstacles: Obstacle[];
  reference?: string;
  display?: Display;
}

/** Start point, then two control points and an end point for every Bézier curve. */
export type Path = Point[];

export interface Result {
  version: 1;
  equipotentials: { voltage: number; path: Path }[];
  fieldLines: { path: Path }[];
  electrodes: { id: string; voltage: number | null; current: number }[];
  accuracy: { mean: number; max: number };
}

// --- Magnetic field ---

export type BodyShape = Exclude<Shape, PointShape>;
/** Arcs have no direction, they are magnetized along the arc. */
export type Magnet = { id: string; remanence: number; direction?: number } & BodyShape;
export type Iron = { id: string; permeability: number } & BodyShape;
export interface Wire { id: string; x: number; y: number; radius: number; current: number }
export interface FieldProbe { id: string; x: number; y: number }

export interface MagnetModel {
  version: 1;
  kind: "magnets";
  window: { width: number; height: number; x?: number; y?: number };
  magnets: Magnet[];
  obstacles: Iron[];
  wires: Wire[];
  probes: FieldProbe[];
  display?: { lines?: number };
}

export interface MagnetResult {
  version: 1;
  kind: "magnets";
  /** The paths run in the direction of the field. */
  fieldLines: { potential: number; path: Path }[];
  probes: { id: string; strength: number; direction: number | null }[];
  accuracy: { mean: number; max: number };
}

// --- Both ---

export type AnyModel = Model | MagnetModel;
export const isMagnets = (model: AnyModel): model is MagnetModel => "kind" in model && model.kind === "magnets";
export interface Models { active: "trough" | "magnets"; trough: Model; magnets: MagnetModel }

export interface Failure { code: string; message: string; objects: string[] }
