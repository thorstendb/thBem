// The state of a tab: model, selection, last result and the steps for undo. Whoever changes the model does
// it here; drawing, panel and a new calculation follow from that.
import type { Kind } from "./kind.ts";
import type { Failure } from "./types.ts";

export type Answer<R> = { result: R } | { failure: Failure };

export class Editor<M, R> {
  readonly kind: Kind<M>;
  model: M;
  /** null: the trough or window */
  selected: string | null = null;
  /** The last valid result. It stays while the model has an error. */
  result: R | null = null;
  failure: Failure | null = null;
  /** The result belongs to an older model. */
  waiting = false;

  #past: M[] = [];
  #future: M[] = [];
  #step: unknown = undefined;
  #solving = false;
  readonly #solve: (model: M) => Promise<Answer<R>>;
  readonly #changed: () => void;

  constructor(kind: Kind<M>, model: M, solve: (model: M) => Promise<Answer<R>>, changed: () => void) {
    this.kind = kind;
    this.model = model;
    this.#solve = solve;
    this.#changed = changed;
  }

  /** Changes with the same `step`, for example all of one drag, are undone together. */
  change(model: M, step: unknown = undefined): void {
    if (model === this.model) return;
    if (step === undefined || step !== this.#step) this.#past.push(this.model);
    this.#step = step;
    this.#future = [];
    this.#set(model);
  }

  select(id: string | null): void {
    if (id === this.selected) return;
    this.selected = id;
    this.#changed();
  }

  get canUndo(): boolean { return this.#past.length > 0; }
  get canRedo(): boolean { return this.#future.length > 0; }

  undo(): void { this.#travel(this.#past, this.#future); }
  redo(): void { this.#travel(this.#future, this.#past); }

  #travel(from: M[], to: M[]): void {
    const model = from.pop();
    if (!model) return;
    to.push(this.model);
    this.#step = undefined;
    this.#set(model);
  }

  #set(model: M): void {
    this.model = model;
    if (!this.kind.find(model, this.selected)) this.selected = null;
    this.waiting = true;
    this.#changed();
    void this.solve();
  }

  /** Only one request is under way. After it the latest model is sent, everything in between is left out. */
  async solve(): Promise<void> {
    this.waiting = true;
    if (this.#solving) return;
    this.#solving = true;
    while (this.waiting) {
      const model = this.model;
      const answer = await this.#solve(model);
      this.waiting = model !== this.model;
      if ("result" in answer) {
        this.result = answer.result;
        this.failure = null;
      } else {
        this.failure = answer.failure;
      }
      this.#changed();
    }
    this.#solving = false;
  }
}
