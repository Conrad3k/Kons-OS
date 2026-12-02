// K1 — the stand's Electron application (0.14.0 step 3, T8): one window as Discord's (a frameless BrowserWindow with its
// own title bar), a text field, a context menu; its title says what happened ("klik N", "tekst <what was typed>").
const { app, BrowserWindow, Menu } = require("electron");
app.whenReady().then(() => {
  const w = new BrowserWindow({ width: 900, height: 600, frame: false, backgroundColor: "#313338" });
  w.loadFile("index.html");
  w.webContents.on("context-menu", () => Menu.buildFromTemplate([{ label: "Kopiuj" }, { label: "Wklej" }]).popup());
});
app.on("window-all-closed", () => app.quit());
