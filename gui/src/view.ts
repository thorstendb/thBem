// Which part of the model is visible. The only place that converts between coordinates of the model and
// pixels on the screen.
import type { Box } from "./geometry.ts";
import type { Point } from "./types.ts";

export class View {
  #center: Point = [0, 0];
  /** Pixels per length */
  #scale = 1;
  #width = 1;
  #height = 1;

  toScreen([x, y]: Point): Point {
    return [this.#width / 2 + (x - this.#center[0]) * this.#scale, this.#height / 2 - (y - this.#center[1]) * this.#scale];
  }
  toModel([x, y]: Point): Point {
    return [this.#center[0] + (x - this.#width / 2) / this.#scale, this.#center[1] - (y - this.#height / 2) / this.#scale];
  }
  /** For a group of SVG elements in coordinates of the model */
  get transform(): string {
    const [x, y] = this.toScreen([0, 0]);
    return `matrix(${this.#scale} 0 0 ${-this.#scale} ${x} ${y})`;
  }
  toLength(pixels: number): number { return pixels / this.#scale; }

  /** The largest power of ten that is not larger than a pixel, so that dragging gives short numbers. */
  round(point: Point): Point {
    const digits = Math.min(Math.max(Math.ceil(Math.log10(this.#scale)), 0), 12);
    return [Number(point[0].toFixed(digits)), Number(point[1].toFixed(digits))];
  }

  resize(width: number, height: number): void {
    this.#width = Math.max(width, 1);
    this.#height = Math.max(height, 1);
  }
  fit(box: Box, border: number): void {
    this.#center = box.center;
    this.#scale = Math.max(Math.min((this.#width - 2 * border) / box.width, (this.#height - 2 * border) / box.height), 1e-9);
  }
  pan([x, y]: Point): void {
    this.#center = [this.#center[0] - x / this.#scale, this.#center[1] + y / this.#scale];
  }
  /** Keeps the point under the mouse where it is. */
  zoom(at: Point, factor: number): void {
    const fixed = this.toModel(at);
    this.#scale *= factor;
    const moved = this.toScreen(fixed);
    this.pan([at[0] - moved[0], at[1] - moved[1]]);
  }
}
