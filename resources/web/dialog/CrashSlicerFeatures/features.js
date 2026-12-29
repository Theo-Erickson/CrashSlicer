// CrashSlicer Features hub. The host (FeaturesDialog.cpp) answers "request_init" with "init", and "set_enabled" with
// "state" (and "switch_failed" when the switch refused).

// The categories in the list's order, with the fallback of each heading.
const CATEGORIES = { modeling: "Modeling", interface: "Interface", preview: "Preview", plugins: "Plugins", branding: "Look" };
const BADGES = { new: "New", updated: "Updated" };
let features = [];
let selectedId = "";

function SendMessage(command, payload = {}) {
  if (!(window.wx && typeof window.wx.postMessage === "function"))
    return;
  window.wx.postMessage(JSON.stringify(Object.assign({ command: command }, payload)));
}

function HandleStudio(value) {
  const payload = (typeof value === "string") ? JSON.parse(value) : value;
  if (!payload || typeof payload !== "object")
    return;
  if (payload.command === "init") {
    features = payload.features || [];
    document.getElementById("showOnUpdate").checked = !!payload.show_on_update;
    document.getElementById("appVersion").textContent = payload.app_version || "";
    RenderList();
    const first = features.find((f) => f.status === "new") || features[0];
    Select(first ? first.id : "");
  } else if (payload.command === "state") {
    const f = features.find((x) => x.id === payload.id);
    if (!f)
      return;
    f.enabled = !!payload.enabled;
    f.restart_pending = !!payload.restart_pending;
    f.failed = false;
    RenderList();
    if (f.id === selectedId)
      RenderDetail(f);
  } else if (payload.command === "switch_failed") {
    // A plugin can fail to load after the user moved on to another feature, so the feature keeps its message.
    const f = features.find((x) => x.id === payload.id);
    if (!f)
      return;
    f.failed = true;
    if (f.id === selectedId)
      RenderDetail(f);
  }
}

function RenderList() {
  const list = document.getElementById("list");
  // The rows are built anew, so put the keyboard focus back on the row that had it.
  const focusedId = list.contains(document.activeElement) ? document.activeElement.dataset.id : "";
  list.replaceChildren();
  document.getElementById("empty").hidden = features.length > 0;
  for (const [category, label] of Object.entries(CATEGORIES)) {
    const members = features.filter((f) => f.category === category);
    if (members.length === 0)
      continue;
    const group = document.createElement("div");
    group.className = "hub-group " + category;
    group.setAttribute("role", "group");
    const heading = document.createElement("div");
    heading.className = "hub-group-head";
    heading.id = "group-" + category;
    const title = document.createElement("span");
    title.textContent = T("cat_" + category, label);
    heading.appendChild(title);
    const switched = members.filter((f) => f.has_switch);
    if (switched.length > 0) {
      const count = document.createElement("span");
      count.className = "hub-count";
      count.textContent = T("count_on", "%s on", switched.filter((f) => f.enabled).length + "/" + switched.length);
      heading.appendChild(count);
    }
    group.setAttribute("aria-labelledby", heading.id);
    group.appendChild(heading);
    list.appendChild(group);
    for (const f of members) {
      const row = document.createElement("div");
      row.className = "hub-row" + (f.id === selectedId ? " selected" : "") + (f.has_switch && !f.enabled ? " off" : "");
      row.setAttribute("role", "option");
      row.setAttribute("aria-selected", f.id === selectedId ? "true" : "false");
      row.tabIndex = f.id === selectedId ? 0 : -1; // one tab stop: the arrow keys move within the list
      row.dataset.id = f.id;
      const name = document.createElement("span");
      name.textContent = f.name;
      row.appendChild(name);
      if (f.status) {
        const badge = document.createElement("span");
        badge.className = "hub-badge " + f.status;
        badge.textContent = T(f.status, BADGES[f.status]);
        row.appendChild(badge);
      }
      const on = !f.has_switch || f.enabled;
      const state = document.createElement("span");
      state.className = "hub-state " + (on ? "on" : "off");
      state.textContent = on ? T("on", "On") : T("off", "Off");
      row.appendChild(state);
      row.addEventListener("click", () => Select(f.id));
      row.addEventListener("keydown", (e) => {
        const step = { ArrowDown: 1, ArrowUp: -1 }[e.key];
        if (!step)
          return;
        e.preventDefault(); // the arrows would scroll the list
        const rows = [...list.querySelectorAll(".hub-row")];
        const next = rows[rows.indexOf(row) + step];
        if (next) {
          next.focus();
          Select(next.dataset.id);
        }
      });
      group.appendChild(row);
      if (f.id === focusedId)
        row.focus({ preventScroll: true });
    }
  }
}

function Select(id) {
  selectedId = id;
  RenderList();
  const f = features.find((x) => x.id === id);
  const detail = document.getElementById("detail");
  detail.hidden = !f;
  if (f) {
    RenderMedia(f);
    RenderDetail(f);
    detail.scrollTop = 0;
  }
}

// Apart from RenderDetail(), so that switching a feature does not restart its GIF.
function RenderMedia(f) {
  const media = document.getElementById("media");
  media.replaceChildren();
  if (f.gif) {
    const img = document.createElement("img");
    img.src = f.gif;
    img.alt = f.name;
    img.addEventListener("error", () => { if (img.isConnected) media.replaceChildren(NoPreview()); });
    media.appendChild(img);
  } else {
    media.appendChild(NoPreview());
  }
}

function NoPreview() {
  const none = document.createElement("div");
  none.className = "hub-media-empty";
  none.textContent = T("no_gif", "No preview yet");
  return none;
}

function RenderDetail(f) {
  document.getElementById("name").textContent = f.name;

  const sw = document.getElementById("switch");
  const swText = document.getElementById("switchText");
  if (f.has_switch) {
    sw.hidden = false;
    sw.checked = !!f.enabled;
    swText.textContent = f.enabled ? T("on", "On") : T("off", "Off");
  } else {
    sw.hidden = true;
    swText.textContent = T("always_on", "Always on");
  }

  const updated = f.updated ? T("updated_on", "Updated %s", f.updated) : T("updated_unknown", "Updated: unknown");
  document.getElementById("meta").textContent = T("version", "Version %s", f.version) + " \u00b7 " + updated;
  const branch = document.getElementById("branch");
  branch.textContent = T("branch", "%s on GitHub", f.branch);
  branch.hidden = !f.branch;
  document.getElementById("restart").hidden = !f.restart_pending;
  const error = document.getElementById("error");
  error.textContent = T("switch_failed", "This feature could not be switched. The log has the reason.");
  error.hidden = !f.failed;
  document.getElementById("description").textContent = f.description;

  const hint = document.getElementById("hint");
  hint.textContent = f.hint || "";
  hint.hidden = !f.hint;
  document.getElementById("settings").hidden = !f.has_settings;
}

document.getElementById("switch").addEventListener("change", (e) => {
  SendMessage("set_enabled", { id: selectedId, on: e.target.checked });
});
document.getElementById("settings").addEventListener("click", () => SendMessage("open_settings", { id: selectedId }));
document.getElementById("branch").addEventListener("click", () => SendMessage("open_branch", { id: selectedId }));
document.getElementById("showOnUpdate").addEventListener("change", (e) => SendMessage("set_show_on_update", { on: e.target.checked }));
document.addEventListener("keydown", (e) => {
  if (e.key === "Escape")
    SendMessage("close_page");
});

TranslatePage();
SendMessage("request_init");
