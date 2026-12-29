// Start of the GUI: loads the models and connects the tabs with the page around them.
import { magnetsTab } from "./magnets/tab.ts";
import { loadModels, openFile } from "./server.ts";
import type { Tab } from "./tab.ts";
import { troughTab } from "./trough/tab.ts";
import { type Failure, isMagnets, type Models } from "./types.ts";

const get = <E extends Element>(id: string): E => document.getElementById(id) as unknown as E;
const message = get<HTMLElement>("message"), accuracy = get<HTMLElement>("accuracy");
const undo = get<HTMLButtonElement>("undo"), redo = get<HTMLButtonElement>("redo"), save = get<HTMLButtonElement>("save");
const open = get<HTMLButtonElement>("open"), file = get<HTMLInputElement>("file"), exportBem = get<HTMLButtonElement>("export");

type TabName = Models["active"];

function showMessage(failure: Failure | null): void {
  message.textContent = failure?.message ?? "";
  message.hidden = failure === null;
}

function download(name: string, content: Blob): void {
  const link = document.createElement("a");
  link.href = URL.createObjectURL(content);
  link.download = name;
  link.click();
  setTimeout(() => URL.revokeObjectURL(link.href), 1000);
}

async function start(): Promise<void> {
  const models = await loadModels();
  const tabs = {
    trough: troughTab(models.trough, () => changed("trough")),
    magnets: magnetsTab(models.magnets, () => changed("magnets")),
  } satisfies Record<TabName, Tab>;
  const buttons: Record<TabName, HTMLButtonElement> = { trough: get("show-trough"), magnets: get("show-magnets") };
  let active: TabName | null = null;
  const tab = (): Tab => tabs[active ?? "trough"];

  /** Everything around the drawing belongs to the active tab. */
  function changed(name: TabName): void {
    if (name !== active) return;
    const { failure, canUndo, canRedo, accuracy: mean } = tab();
    showMessage(failure);
    document.body.classList.toggle("outdated", failure !== null);
    undo.disabled = !canUndo;
    redo.disabled = !canRedo;
    exportBem.disabled = failure !== null;
    accuracy.textContent = mean && `Accurate to ${mean} on average`;
  }

  function show(name: TabName): void {
    if (name === active) return;
    active = name;
    get("drawing").replaceWith(tabs[name].svg);
    get("panel").replaceWith(tabs[name].panel);
    for (const [other, button] of Object.entries(buttons)) button.setAttribute("aria-selected", String(other === name));
    exportBem.hidden = name !== "trough";
    void tabs[name].solve();  // the program also remembers which tab was used last
    tabs[name].refresh();
  }
  for (const name of ["trough", "magnets"] as const) buttons[name].onclick = () => show(name);

  undo.onclick = () => tab().undo();
  redo.onclick = () => tab().redo();
  get<HTMLButtonElement>("fit").onclick = () => tab().fit();
  save.onclick = () => download(active === "magnets" ? "magnets.json" : "model.json", new Blob([tab().file], { type: "application/json" }));
  exportBem.onclick = async () => {
    const response = await fetch("/model.bem");
    if (response.ok) download("model.bem", await response.blob());
    else showMessage(((await response.json()) as { error: Failure }).error);
  };
  open.onclick = () => file.click();
  const load = async (chosen: File) => {
    try {
      const model = await openFile(chosen.name, await chosen.text());
      if (isMagnets(model)) {
        show("magnets");
        tabs.magnets.open(model);
      } else {
        show("trough");
        tabs.trough.open(model);
      }
    } catch (failure) {
      showMessage(failure as Failure);
    }
  };
  /** One file after the other, so that the last one counts and not the one whose answer comes last. */
  let loading = Promise.resolve();
  const read = (chosen: File | undefined) => { if (chosen) loading = loading.then(() => load(chosen)); };
  file.onchange = () => { read(file.files?.[0]); file.value = ""; };
  document.addEventListener("dragover", (event) => event.preventDefault());
  document.addEventListener("drop", (event) => { event.preventDefault(); read(event.dataTransfer?.files[0]); });

  document.addEventListener("keydown", (event) => {
    if (event.target instanceof HTMLInputElement || event.target instanceof HTMLSelectElement) return;
    const command = event.ctrlKey || event.metaKey, key = event.key.toLowerCase();
    if (command && key === "z") event.shiftKey ? tab().redo() : tab().undo();
    else if (command && key === "y") tab().redo();
    else if (key === "escape") tab().deselect();
    else if (!(key === "delete" || key === "backspace") || !tab().removeSelected()) return;
    event.preventDefault();
  });

  show(models.active);
}

start().catch((failure: Failure) => showMessage(failure));
