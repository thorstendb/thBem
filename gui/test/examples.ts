// The example files, which the tests of the program read as well.
import { readdirSync, readFileSync } from "node:fs";
import type { Model } from "../src/types.ts";

const folder = new URL("../../examples/", import.meta.url);
export const examples: { name: string; model: Model }[] = readdirSync(folder)
  .filter((name) => name.endsWith(".json"))
  .map((name) => ({ name, model: JSON.parse(readFileSync(new URL(name, folder), "utf8")) as Model }));
export const example = (name: string): Model => structuredClone(examples.find((e) => e.name === name + ".json")!.model);
