// Tests a finished archive like a user: node package/test.mjs <archive> <version>
import assert from "node:assert/strict";
import { execFileSync, spawn } from "node:child_process";
import { existsSync, mkdtempSync, readdirSync, readFileSync, rmSync } from "node:fs";
import { tmpdir } from "node:os";
import { basename, join, resolve } from "node:path";

const [archive, version] = process.argv.slice(2);
const folder = mkdtempSync(join(tmpdir(), "thbem-package-"));
let running;
try {
  // tar of macOS and Windows also reads .zip. Windows has a second tar that does not.
  const tar = process.platform === "win32" ? join(process.env.SystemRoot, "System32", "tar.exe") : "tar";
  execFileSync(tar, ["-xf", resolve(archive)], { cwd: folder });
  const name = basename(archive).replace(/\.(zip|tar\.gz)$/, "");
  assert.deepEqual(readdirSync(folder), [name]);
  assert.ok(name.startsWith(`thbem-${version}-`), name);
  const root = join(folder, name), program = join(root, process.platform === "win32" ? "thbem.exe" : "thbem");
  for (const file of ["README.txt", "LICENSE.txt", "examples/start.bem", "licenses/cxxopts.txt", "licenses/cpp-httplib.txt", "licenses/nlohmann-json.txt"]) assert.ok(existsSync(join(root, file)), file);
  if (process.platform !== "darwin") for (const file of ["OpenBLAS.txt", "LAPACK.txt"]) assert.ok(existsSync(join(root, "licenses", file)), file);

  const run = (...options) => execFileSync(program, options, { cwd: root, encoding: "utf8" });
  assert.equal(run("--version").trimEnd(), `thbem ${version}`);
  const result = (...options) => {
    run(...options, "-o", "result.json");
    return JSON.parse(readFileSync(join(root, "result.json"), "utf8"));
  };
  const probe = (...options) => result(...options).electrodes.find(({ id }) => id === "probe").voltage;
  assert.ok(Math.abs(probe() - 15) < 1e-9);
  assert.ok(Math.abs(probe("-i", "examples/all-fields.json") - 1.427) < 1e-3);
  assert.ok(Math.abs(result("-i", "examples/magnets-start.json").probes[0].strength - 258.836) < 0.01);  // millitesla

  running = spawn(program, ["--port", "0"], { stdio: ["ignore", "pipe", "inherit"] });
  const address = await new Promise((found, failed) => {
    running.stdout.on("data", (text) => { const match = /http:\/\/[\d.]+:\d+/.exec(String(text)); if (match) found(match[0]); });
    running.on("exit", () => failed(new Error("The program ended.")));
  });
  assert.match(await (await fetch(address)).text(), /<title>thBem<\/title>/);
  console.log(`${basename(archive)}: ok`);
} finally {
  if (running && running.exitCode === null) {
    const ended = new Promise((done) => running.once("exit", done));
    running.kill();
    await ended;
  }
  rmSync(folder, { recursive: true, force: true, maxRetries: 10, retryDelay: 200 });
}
