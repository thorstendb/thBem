// The example files, which the tests of the program read as well.
import { readdirSync, readFileSync } from "node:fs";
import { type AnyModel, isMagnets, type MagnetModel, type Model } from "../src/types.ts";

const folder = new URL("../../examples/", import.meta.url);
const all = readdirSync(folder)
  .filter((name) => name.endsWith(".json"))
  .map((name) => ({ name, model: JSON.parse(readFileSync(new URL(name, folder), "utf8")) as AnyModel }));

export const examples = all.filter((e): e is { name: string; model: Model } => !isMagnets(e.model));
export const example = (name: string): Model => structuredClone(examples.find((e) => e.name === name + ".json")!.model);
export const magnetExamples = all.filter((e): e is { name: string; model: MagnetModel } => isMagnets(e.model));
/** `name` without "magnets-" */
export const magnetExample = (name: string): MagnetModel => structuredClone(magnetExamples.find((e) => e.name === `magnets-${name}.json`)!.model);
