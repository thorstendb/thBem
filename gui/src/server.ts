// All requests to the program. Section "Verbindung zum Browser" of the specification.
import type { Answer } from "./editor.ts";
import type { Failure, Model, Result } from "./types.ts";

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

/** Throws the failure if there is no model. */
export async function loadModel(): Promise<Model> {
  const answer = await request<Model>("/model");
  if ("failure" in answer) throw answer.failure;
  return answer.value;
}

export async function solve(model: Model): Promise<Answer> {
  const answer = await request<Result>("/solve", JSON.stringify(model));
  return "failure" in answer ? { failure: answer.failure } : { result: answer.value };
}

/** Reads a file as the program does. A model that cannot be solved may still be opened and corrected. */
export async function openFile(name: string, text: string): Promise<Model> {
  if (name.toLowerCase().endsWith(".bem")) {
    const answer = await request<Model>("/import", text);
    if ("failure" in answer) throw answer.failure;
    return answer.value;
  }
  const answer = await request<Result>("/solve", text);
  if ("failure" in answer && answer.status !== 422) throw answer.failure;
  const model = JSON.parse(text) as Model;
  return { ...model, electrodes: model.electrodes ?? [], obstacles: model.obstacles ?? [] };
}
