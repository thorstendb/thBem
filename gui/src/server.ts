// All requests to the program. Section "Verbindung zum Browser" of the specification.
import type { Answer } from "./editor.ts";
import type { AnyModel, Failure, MagnetModel, MagnetResult, Model, Models, Result } from "./types.ts";
import { isMagnets } from "./types.ts";

const stopped: Failure = { code: "stopped", message: "The program thbem is not running any more. Start it again.", objects: [] };

async function request<T>(path: string, body?: string): Promise<{ value: T } | { failure: Failure; status: number }> {
  try {
    const response = await fetch(path, body === undefined ? {} : { method: "POST", body });
    const json = await response.json();
    return response.ok ? { value: json as T } : { failure: (json as { error: Failure }).error, status: response.status };
  } catch {
    return { failure: stopped, status: 0 };
  }
}

/** The models of both tabs. Throws the failure if there are none. */
export async function loadModels(): Promise<Models> {
  const answer = await request<Models>("/models");
  if ("failure" in answer) throw answer.failure;
  return answer.value;
}

async function solveAny<R>(model: AnyModel): Promise<Answer<R>> {
  const answer = await request<R>("/solve", JSON.stringify(model));
  return "failure" in answer ? { failure: answer.failure } : { result: answer.value };
}
export const solve = (model: Model): Promise<Answer<Result>> => solveAny(model);
export const solveMagnets = (model: MagnetModel): Promise<Answer<MagnetResult>> => solveAny(model);

/** Reads a file as the program does. A model that cannot be solved may still be opened and corrected. */
export async function openFile(name: string, text: string): Promise<AnyModel> {
  if (name.toLowerCase().endsWith(".bem")) {
    const answer = await request<Model>("/import", text);
    if ("failure" in answer) throw answer.failure;
    return answer.value;
  }
  const answer = await request("/solve", text);
  if ("failure" in answer && answer.status !== 422) throw answer.failure;
  const model = JSON.parse(text) as AnyModel;
  if (isMagnets(model)) return { ...model, magnets: model.magnets ?? [], obstacles: model.obstacles ?? [], wires: model.wires ?? [], probes: model.probes ?? [] };
  const { kind: _kind, ...trough } = model as Model & { kind?: string };
  return { ...trough, electrodes: model.electrodes ?? [], obstacles: model.obstacles ?? [] };
}
