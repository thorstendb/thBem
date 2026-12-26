// Puts HTML, CSS and the translated TypeScript into one page: node build.mjs <output file>
import { readFile, writeFile } from "node:fs/promises";
import { build } from "esbuild";

const result = await build({
  entryPoints: ["src/main.ts", "src/style.css"],
  bundle: true,
  minify: true,
  target: "es2023",
  legalComments: "none",
  outdir: "out",
  write: false,
});
const text = (ending) => result.outputFiles.find((file) => file.path.endsWith(ending)).text;

const page = (await readFile("src/index.html", "utf8"))
  .replace("/* style */", () => text(".css"))
  .replace("/* script */", () => text(".js"));
await writeFile(process.argv[2], page);
