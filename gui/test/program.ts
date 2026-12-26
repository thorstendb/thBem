// Starts the program that is named by the environment variable THBEM.
import { spawn } from "node:child_process";

export const program = process.env["THBEM"];

export async function startProgram(...options: string[]): Promise<{ address: string; stop: () => void }> {
  const running = spawn(program!, ["--port", "0", ...options], { stdio: ["ignore", "pipe", "inherit"] });
  const address = await new Promise<string>((found, failed) => {
    running.stdout.on("data", (text) => { const match = /http:\/\/[\d.]+:\d+/.exec(String(text)); if (match) found(match[0]); });
    running.on("exit", () => failed(new Error("The program ended.")));
  });
  return { address, stop: () => running.kill() };
}
