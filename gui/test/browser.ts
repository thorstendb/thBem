// Controls Chrome over its debugging port, just enough for browser.test.ts. No library is needed for that.
import { spawn } from "node:child_process";
import { existsSync, mkdtempSync, rmSync } from "node:fs";
import { tmpdir } from "node:os";
import { join } from "node:path";
import type { Point } from "../src/types.ts";

export const chrome = [
  process.env["CHROME"],
  "/Applications/Google Chrome.app/Contents/MacOS/Google Chrome",
  "/usr/bin/google-chrome",
  "C:\\Program Files\\Google\\Chrome\\Application\\chrome.exe",
].find((path) => path && existsSync(path));

export class Browser {
  readonly errors: string[] = [];
  #next = 1;
  readonly #waiting = new Map<number, { done: (value: any) => void; failed: (error: Error) => void }>();
  readonly #socket: WebSocket;
  readonly #close: () => void;

  private constructor(socket: WebSocket, close: () => void) {
    this.#socket = socket;
    this.#close = close;
    socket.onmessage = ({ data }) => {
      const { id, result, error, method, params } = JSON.parse(String(data));
      if (method === "Runtime.exceptionThrown") this.errors.push(params.exceptionDetails.exception?.description ?? params.exceptionDetails.text);
      if (method === "Runtime.consoleAPICalled" && params.type === "error") this.errors.push(JSON.stringify(params.args));
      if (error) this.#waiting.get(id)?.failed(new Error(error.message));
      else this.#waiting.get(id)?.done(result);
      this.#waiting.delete(id);
    };
  }

  /** A window of its own with an empty profile, so nothing of the user is touched. */
  static async open(address: string, width = 1200, height = 800): Promise<Browser> {
    const profile = mkdtempSync(join(tmpdir(), "thbem-chrome-"));
    const running = spawn(chrome!, ["--headless=new", "--remote-debugging-port=0", `--user-data-dir=${profile}`, `--window-size=${width},${height}`, "--no-first-run", "--disable-extensions", "about:blank"], { stdio: ["ignore", "ignore", "pipe"] });
    const debugging = await new Promise<string>((found, failed) => {
      let text = "";
      running.stderr.on("data", (part) => { const match = /ws:\/\/([\d.:]+)\//.exec((text += part)); if (match) found(match[1]!); });
      running.on("exit", () => failed(new Error("Chrome ended: " + text)));
    });
    const pages = (await (await fetch(`http://${debugging}/json`)).json()) as { type: string; webSocketDebuggerUrl: string }[];
    const socket = new WebSocket(pages.find((page) => page.type === "page")!.webSocketDebuggerUrl);
    await new Promise((done) => (socket.onopen = done));
    const browser = new Browser(socket, () => {
      running.once("exit", () => rmSync(profile, { recursive: true, force: true, maxRetries: 5, retryDelay: 100 }));
      running.kill();
    });
    await browser.send("Runtime.enable");
    await browser.send("Page.enable");
    await browser.send("Emulation.setDeviceMetricsOverride", { width, height, deviceScaleFactor: 1, mobile: false });
    await browser.send("Page.navigate", { url: address });
    await browser.until(`document.querySelectorAll(".equipotential").length > 0`);
    return browser;
  }
  close(): void { this.#socket.close(); this.#close(); }

  send(method: string, params: object = {}): Promise<any> {
    const id = this.#next++;
    this.#socket.send(JSON.stringify({ id, method, params }));
    return new Promise((done, failed) => this.#waiting.set(id, { done, failed }));
  }

  /** Value of an expression in the page */
  async read<T = any>(expression: string): Promise<T> {
    const { result, exceptionDetails } = await this.send("Runtime.evaluate", { expression, awaitPromise: true, returnByValue: true });
    if (exceptionDetails) throw new Error(exceptionDetails.exception?.description ?? exceptionDetails.text);
    return result.value;
  }
  async until(condition: string): Promise<void> {
    for (const start = Date.now(); Date.now() - start < 15000;) {
      if (await this.read(`Boolean(${condition})`)) return;
      await new Promise((done) => setTimeout(done, 20));
    }
    throw new Error("Waited in vain for " + condition);
  }

  async mouse(type: "Pressed" | "Moved" | "Released", [x, y]: Point): Promise<void> {
    await this.send("Input.dispatchMouseEvent", { type: "mouse" + type, x, y, button: "left", buttons: type === "Released" ? 0 : 1, clickCount: 1 });
  }
  async click(at: Point): Promise<void> { await this.mouse("Pressed", at); await this.mouse("Released", at); }
  async drag(from: Point, to: Point, steps = 5): Promise<void> {
    await this.mouse("Pressed", from);
    for (let i = 1; i <= steps; ++i) await this.mouse("Moved", [from[0] + ((to[0] - from[0]) * i) / steps, from[1] + ((to[1] - from[1]) * i) / steps]);
    await this.mouse("Released", to);
  }
  async key(key: string, modifiers = 0): Promise<void> {
    const code = key.length === 1 ? key.toUpperCase().charCodeAt(0) : { Delete: 46, Escape: 27, Enter: 13 }[key];
    for (const type of ["rawKeyDown", "keyUp"]) await this.send("Input.dispatchKeyEvent", { type, key, modifiers, windowsVirtualKeyCode: code });
  }

  async screenshot(dark = false): Promise<Buffer> {
    await this.send("Emulation.setEmulatedMedia", { features: [{ name: "prefers-color-scheme", value: dark ? "dark" : "light" }] });
    const { data } = await this.send("Page.captureScreenshot", { format: "png" });
    return Buffer.from(data, "base64");
  }
}
