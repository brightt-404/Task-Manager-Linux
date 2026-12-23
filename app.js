const $ = (s) => document.querySelector(s),
  all = (s) => Array.from(document.querySelectorAll(s)),
  put = (s, v) => ($(s).textContent = v);
const esc = (v) =>
  String(v ?? "—").replace(
    /[&<>"']/g,
    (x) =>
      ({ "&": "&amp;", "<": "&lt;", ">": "&gt;", '"': "&quot;", "'": "&#39;" })[
        x
      ],
  );
const fmt = (n, u = "", d = 1) =>
    typeof n === "number" && n >= 0 ? n.toFixed(d) + u : "—",
  pct = (n) => fmt(n, "%"),
  clock = (t) => t?.slice(11, 23) || "—";
let view = 0,
  data,
  points = [],
  fixed = null,
  tree = false,
  focusKey,
  selection,
  notice = "",
  cursor = null;
const titles = [
  "Overview",
  "Processes",
  "Performance",
  "Diagnostics",
  "History",
  "System information",
  "Startup apps",
  "Users",
  "Services",
  "Hardware & sensors",
  "IPC & synchronization",
  "PID monitor",
];
function tab(n) {
  if (n !== 4) stopReplay();
  closeMenu();
  view = n;
  if (n === 10) scanIPC();
  $("main").scrollTop = 0;
  if (n === 6 || n === 8) loadList(n);
  all("section").forEach((el, k) => (el.hidden = n !== k));
  all("nav button").forEach((b, i) => b.classList.toggle("active", i === n));
  put("#title", titles[n]);
  if (data?.now.seq) render();
}
all("nav button").forEach((b, i) => (b.onclick = () => tab(i)));
$("#more").onclick = () => tab(1);
function table(sel, headers, rows, keys = [], depth = []) {
  let before = $(sel).querySelector(".scroll"),
    x = before?.scrollLeft || 0,
    y = before?.scrollTop || 0;
  $(sel).innerHTML =
    '<div class="scroll"><table><thead><tr>' +
    headers.map((h) => "<th>" + esc(h) + "</th>").join("") +
    "</tr></thead><tbody>" +
    rows
      .map(
        (r, i) =>
          "<tr " +
          (keys[i]
            ? 'class="open" data-id="' + esc(keys[i]) + '" tabindex="0"'
            : "") +
          ">" +
          r
            .map(
              (v, k) =>
                "<td" +
                (k === 0 && depth[i]
                  ? ' style="padding-left:' +
                    (12 + 15 * Math.min(depth[i], 22)) +
                    'px"'
                  : "") +
                ">" +
                esc(v) +
                "</td>",
            )
            .join("") +
          "</tr>",
      )
      .join("") +
    "</tbody></table></div>";
  $(sel).firstChild.scrollTop = y;
  $(sel).firstChild.scrollLeft = x;
}
function stat(label, value, p) {
  return (
    '<div class="stat"><b>' +
    esc(value) +
    "</b>" +
    esc(label) +
    (p >= 0 && p != null
      ? '<div class="meter"><div style="width:' +
        Math.min(p, 100) +
        "%;background:" +
        (p > 85 ? "#e0941b" : "#7746ed") +
        '"></div></div>'
      : "") +
    "</div>"
  );
}
const states = {
  R: "Running / ready",
  S: "Sleeping",
  D: "Uninterruptible",
  T: "Stopped",
  Z: "Zombie",
  I: "Idle",
};
function procTable(sel, rows, depth = []) {
  table(
    sel,
    [
      "Process",
      "PID",
      "CPU (%)",
      "RSS (MiB)",
      "Read KiB/s",
      "Write KiB/s",
      "Threads",
      "State",
      "User",
      "UID",
      "PPID",
    ],
    rows.map((r) => [
      r.name,
      r.pid,
      fmt(r.cpu),
      fmt(r.rss),
      fmt(r.read),
      fmt(r.write),
      r.threads,
      states[r.state] || r.state,
      r.user,
      r.uid,
      r.ppid,
    ]),
    rows.map((r) => r.key),
    depth,
  );
}
function processes() {
  const source = fixed || data.rows,
    filter = $("#state").value,
    key = $("#sort").value,
    q = $("#find").value.trim().toLowerCase();
  let rows = source
      .slice()
      .sort((a, b) => (key === "pid" ? a.pid - b.pid : b[key] - a[key])),
    order = [],
    levels = [];
  function add(r, d) {
    if (
      (!filter || r.state === filter) &&
      (r.name.toLowerCase().includes(q) ||
        String(r.pid).includes(q) ||
        r.user?.toLowerCase().includes(q) ||
        String(r.uid) === q)
    ) {
      order.push(r);
      levels.push(d);
    }
  }
  if (tree) {
    const seen = new Set(),
      ids = new Set(rows.map((r) => r.pid)),
      groups = new Map();
    for (let r of rows) {
      if (!groups.has(r.ppid)) groups.set(r.ppid, []);
      groups.get(r.ppid).push(r);
    }
    for (let r of [...rows.filter((p) => !ids.has(p.ppid)), ...rows]) {
      let stack = [[r, 0]];
      while (stack.length) {
        let [p, d] = stack.pop();
        if (seen.has(p.pid)) continue;
        seen.add(p.pid);
        add(p, d);
        for (let a of (groups.get(p.pid) || []).slice().reverse())
          stack.push([a, d + 1]);
      }
    }
  } else rows.forEach((r) => add(r, 0));
  put(
    "#summary",
    order.length +
      " / " +
      source.length +
      " processes · 100% CPU equals one logical core · Select a row to inspect or manage it.",
  );
  procTable("#procs", order, levels);
}
for (let id of ["#find", "#state", "#sort"]) $(id).oninput = processes;
$("#tree").onclick = () => {
  tree = !tree;
  put("#tree", tree ? "List view" : "Process tree");
  processes();
};
$("#freeze").onclick = () => {
  fixed = fixed ? null : data.rows;
  put("#freeze", fixed ? "Resume" : "Freeze list");
  processes();
};
function render() {
  let s = data.now,
    a = data.alerts;
  for (const b of all("#rates button")) {
    b.setAttribute("aria-pressed", String(+b.dataset.ms === data.period));
    b.disabled = !!data.pending;
    b.title = data.pending
      ? "Measuring"
      : (1000 / +b.dataset.ms).toLocaleString("en-US", {
          maximumFractionDigits: 2,
        }) + " Hz";
  }
  put("#count", a.length);
  put("#host", (data.wsl ? "Ubuntu · WSL" : "Linux") + "   /   " + data.host);
  if (view === 0) {
    let missing = [
      !s.disk.length ? "disk" : "",
      !s.net.length ? "network" : "",
      !Object.keys(s.psi).length ? "PSI" : "",
    ].filter(Boolean);
    let title = a.length
      ? a[0].title
      : s.seq < 3
        ? "Collecting samples"
        : "No sustained pressure detected";
    let detail = a.length
      ? a[0].evidence
      : s.count +
        " processes · " +
        s.threads +
        " threads · " +
        fmt(s.load, "", 2) +
        " 1-minute load";
    $("#health").className = a.length ? "warn" : "";
    $("#health").innerHTML =
      "<div><b>" +
      esc(title) +
      "</b><small>" +
      esc(detail) +
      (missing.length ? " · Unavailable " + missing.join(", ") : "") +
      '</small></div><button id="check">Diagnostics →</button>';
    $("#check").onclick = () => tab(3);
    summary(s);
  } else if (view === 1) {
    if (!fixed) processes();
  } else if (view === 2) {
    performancePanel(s);
    extras(s);
    $("#cores").innerHTML = Object.entries(s.cores)
      .map(([k, v]) => stat(k.toUpperCase(), pct(v), v))
      .join("");
    $("#mem").innerHTML =
      stat("Available RAM", fmt(s.available / 1024, " GiB", 2)) +
      stat("Swap used", fmt(s.swapUsed) + " / " + fmt(s.swap, " MiB")) +
      stat("Page faults / s", fmt(s.vm.pgfault)) +
      stat("Major faults / s", fmt(s.vm.pgmajfault)) +
      stat(
        "Swap in / out (pages/s)",
        fmt(s.vm.pswpin) + " / " + fmt(s.vm.pswpout),
      ) +
      stat("Free space /", fmt(s.free) + " / " + fmt(s.capacity, " GiB")) +
      stat("Uptime", fmt(s.uptime / 3600, " h"));
    $("#mem").innerHTML += Object.entries(s.memory || {})
      .map(([k, v]) => stat(k, fmt(v, " MiB")))
      .join("");
    if (s.disk.length)
      table(
        "#disks",
        [
          "Disk",
          "Read MiB/s",
          "Write MiB/s",
          "Busy %",
          "IOPS",
          "Avg latency ms",
        ],
        s.disk.map((r) => [r[0], ...r.slice(1).map((x) => fmt(x))]),
      );
    else put("#disks", "Block device counters are unavailable.");
    if (s.net.length)
      table(
        "#network",
        ["Name", "Receive KiB/s", "Send KiB/s", "Errors", "Dropped"],
        s.net.map((r) => [r[0], fmt(r[1]), fmt(r[2]), r[3], r[4]]),
      );
    else put("#network", "No network interface other than loopback detected.");
  } else if (view === 3) {
    issues();
    worker(s);
  } else {
    if (view > 4) return other(s);
    historyPanel();
  }
}
function past() {
  let m = (recording || points)[+$("#moment").value];
  if (!m) return;
  put(
    "#past",
    clock(m.at) +
      " · CPU " +
      pct(m.cpu) +
      " · RAM " +
      pct(m.ram) +
      " · " +
      (m.alerts.join(", ") || "No alerts") +
      " · Top CPU " +
      m.top.map((v) => v[1] + " (" + v[0] + ")").join(", "),
  );
}
$("#moment").oninput = () => {
  stopReplay();
  cursor = true;
  timeline(recording || points);
  past();
};
function renderEvent(e) {
  let html =
    '<div class="row"><b>' +
    esc(e.action) +
    "</b> · " +
    clock(e.at) +
    "<p>" +
    esc(e.note) +
    "</p>";
  if (e.after) {
    let names = {
      cpu: "System CPU (%)",
      ram: "RAM (%)",
      busy: "Disk busy (%)",
      proc: "Process CPU (%)",
      rss: "RSS (MiB)",
      work: "Work blocks per second",
    };
    html +=
      '<div class="scroll"><table><tr><th>Metric</th><th>Before</th><th>After</th><th>Change</th></tr>';
    for (let [k, name] of Object.entries(names)) {
      let x = e.before[k],
        y = e.after[k];
      if (x == null && y == null) continue;
      html +=
        "<tr><td>" +
        name +
        "</td><td>" +
        fmt(x, "", 2) +
        "</td><td>" +
        fmt(y, "", 2) +
        "</td><td>" +
        (x != null && y != null ? (y - x).toFixed(2) : "—") +
        "</td></tr>";
    }
    html +=
      "</table></div><p>" +
      (e.gone ? "Process exited. Only available samples are included. " : "") +
      "Up to five samples per period. Lower CPU usage may reflect less work.</p>";
  }
  return html + "</div>";
}
function issues() {
  $("#issues").innerHTML =
    data.alerts
      .map(
        (a) =>
          '<div class="row"><h3>' +
          esc(a.title) +
          " · " +
          clock(a.since) +
          "</h3><p>" +
          esc(a.evidence) +
          "</p>" +
          esc(a.plan) +
          (a.key
            ? '<p><button data-id="' +
              esc(a.key) +
              '">View PID ' +
              esc(a.key.split("-")[0]) +
              "</button></p>"
            : "") +
          "</div>",
      )
      .join("") ||
    "<p>No active alerts. Monitoring CPU, RAM, I/O, free space, network errors and zombies at the selected interval.</p>";
  let op = data.pending,
    done = data.history.find((e) => e.after);
  const step = op ? 4 : data.alerts.length ? 3 : done ? 4 : 0;
  all("#flow span").forEach(
    (el, i) => (el.className = i === step ? "now" : i < step ? "ok" : ""),
  );
  $("#outcome").innerHTML = op
    ? "<p>Measuring · " + op.n + " / 5 samples</p>"
    : done
      ? renderEvent(done)
      : "<p>Take an action or mark a manual change to compare results.</p>";
  put("#try", data.demo ? "Stop test" : "Start test");
  $("#reduce").hidden = !data.demo || !!op;
  $("#reduce").disabled = !data.ready;
  put(
    "#trial",
    data.demo
      ? "Tracking PID " +
          data.demo.split("-")[0] +
          ". Wait for five samples before reducing the load."
      : "The test runs on one thread for up to 90 seconds. Only the test process can be throttled automatically.",
  );
}
async function act(op, key, msg) {
  if (!confirm(msg)) return;
  try {
    let r = await (
      await fetch("action", {
        method: "POST",
        headers: { "X-ET4291": "local" },
        body: JSON.stringify({ op, key }),
      })
    ).json();
    if (r.error) throw Error(r.error);
    $("#drawer").close();
    tab(3);
  } catch (e) {
    alert(e.message);
  }
}
$("#try").onclick = () =>
  data.demo
    ? act("stopdemo", "", "Stop the test process?")
    : act(
        "demo",
        "",
        "Generate about 82% load on one core for up to 90 seconds?",
      );
$("#reduce").onclick = () =>
  act(
    "reduce",
    data.demo,
    "Reduce the test duty cycle from 82% to 20% and measure again?",
  );
$("#mark").onclick = () =>
  act("mark", "", "Compare system metrics after your manual change?");
async function inspect(k) {
  let p = data.rows.find((r) => r.key === k);
  if (!p) return alert("This PID is no longer listed.");
  let d = await (await fetch("pid/" + k)).json();
  if (!d.memory) return alert("Process changed or exited.");
  detailPanel(d, k);
  put("#pname", p.name + " · PID " + p.pid);
  let children = data.rows.filter((r) => r.ppid === p.pid);
  $("#details").innerHTML =
    stat("Parent PID", p.ppid) +
    stat("UID", p.uid) +
    stat("State", states[p.state] || p.state) +
    stat("CPU", pct(p.cpu)) +
    stat("Resident memory", fmt(p.rss, " MiB")) +
    stat("Open file descriptors", d.fd ?? "—") +
    stat("Child processes", children.length) +
    stat("Threads", p.threads);
  $("#actions").replaceChildren();
  if (d.allowed) {
    for (let [op, label] of [
      p.state === "T" ? ["resume", "Resume"] : ["pause", "Pause"],
      ["term", "Request termination"],
    ]) {
      let b = document.createElement("button");
      b.textContent = label;
      b.className = op === "term" ? "danger" : "";
      b.onclick = () =>
        act(
          op,
          k,
          label +
            " " +
            p.name +
            " (PID " +
            p.pid +
            ")? This may interrupt work or discard unsaved data.",
        );
      $("#actions").append(b);
    }
  } else
    put(
      "#actions",
      "Read only · Protected PID, insufficient permissions or pidfd unavailable.",
    );
  table("#tids", ["TID", "Thread name", "State", "Last CPU"], d.threads || []);
  $("#drawer").showModal();
}
document.addEventListener("click", (e) => {
  let el = e.target.closest("[data-id]");
  if (el) inspect(el.dataset.id);
});
$("#close").onclick = () => $("#drawer").close();
function save(name, body) {
  let a = document.createElement("a");
  a.download = name;
  a.href = URL.createObjectURL(
    new Blob([body], { type: "text/plain;charset=utf-8" }),
  );
  a.click();
  setTimeout(() => URL.revokeObjectURL(a.href), 1000);
}
$("#export").onclick = () => {
  if (data)
    save(
      "ET4291.json",
      JSON.stringify(
        {
          host: data.host,
          wsl: data.wsl,
          now: data.now,
          alerts: data.alerts,
          events: data.history,
        },
        null,
        2,
      ),
    );
};
$("#csv").onclick = () => {
  let cols = [
    "at",
    "period_ms",
    "elapsed_ms",
    "usr",
    "sys",
    "idle",
    "wait",
    "steal",
    "ghz",
    "temp",
    "power",
    "gpu",
    "cpu",
    "ram",
    "busy",
    "read",
    "write",
    "rx",
    "tx",
    "count",
    "threads",
    "zombies",
  ];
  save(
    "ET4291.csv",
    cols.join(",") +
      "\n" +
      points.map((p) => cols.map((c) => p[c] ?? "").join(",")).join("\n"),
  );
};
async function refresh() {
  try {
    let a = await (await fetch("state")).json();
    if (a.error) throw Error(a.error);
    if (a.now.seq && a.now.seq !== data?.now.seq) {
      data = a;
      if (!points.length || points.at(-1).seq + 1 !== a.now.seq)
        points = (await (await fetch("window")).json()).filter(
          (p) => p.seq <= a.now.seq,
        );
      else points.push(a.now);
      if (points.length > 600) points.shift();
      put("#error", "");
      render();
    }
  } catch (e) {
    put("#error", "Data update failed · " + e.message);
  }
  setTimeout(refresh, Math.min(700, (data?.period || 1000) * 0.45));
}
refresh();

for (const b of all("#rates button"))
  b.onclick = async () => {
    try {
      const key = +b.dataset.ms;
      const r = await fetch("action", {
        method: "POST",
        headers: { "X-ET4291": "local" },
        body: JSON.stringify({ op: "period", key }),
      });
      if (!r.ok)
        throw Error((await r.json()).error || "Could not change the interval");
      for (const other of all("#rates button"))
        other.setAttribute("aria-pressed", String(other === b));
      if (data) data.period = key;
    } catch (e) {
      alert(e.message);
    }
  };
const paths = [
  "M3 3h7v7H3zM14 3h7v7h-7zM3 14h7v7H3zM14 14h7v7h-7z",
  "M8 5h13M8 12h13M8 19h13M3 5h1M3 12h1M3 19h1",
  "M3 20V4M3 20h18M8 16V9M13 16V4M18 16v-5",
  "M12 3 2 20h20L12 3Zm0 6v4m0 3v.2",
  "M3 10a9 9 0 1 1 2 8M3 5v5h5M12 7v5l4 2",
  "M5 5h14v14H5zM9 9h6v6H9zM9 2v3m6-3v3M9 19v3m6-3v3M2 9h3m-3 6h3m14-6h3m-3 6h3",
  "M2 6h20v12H2zM6 10v4m4-4v4m4-4v4m4-4v4",
  "M3 14h18v6H3zM3 14l4-10h10l4 10M6 17h1m3 0h1",
  "M2 9Q12 0 22 9M5 13q7-7 14 0M9 17q3-3 6 0M12 20h.1",
];
function icon(i) {
  return (
    '<svg aria-hidden="true" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="1.8" stroke-linejoin="round" stroke-linecap="round"><path d="' +
    paths[i] +
    '"/></svg>'
  );
}
paths.push(
  "M4 4h16v13H4zM12 17v4M8 21h8",
  "M6 3l14 9-14 9z",
  "M15 21v-3a6 6 0 0 0-12 0v3M9 3a4 4 0 1 0 .1 0M16 4q6 4 0 7M17 13q5 2 4 8",
  "M4 6h16M4 12h16M4 18h16M8 4v4M16 10v4M9 16v4",
  "M2 12h5l3-9 4 18 3-9h5",
  "M9 3h6v6H9zM12 9v4M5 17v-4h14v4M2 17h6v4H2zM16 17h6v4h-6z",
  "M3 4h18v16H3zM6 13h3l2-5 3 8 2-4h2",
);
all("nav button").forEach((b, i) =>
  b.insertAdjacentHTML("afterbegin", icon(i < 5 ? i : i + 4)),
);
$("#screen").onclick = () =>
  document.fullscreenElement
    ? document.exitFullscreen()
    : document.documentElement.requestFullscreen();
document.onfullscreenchange = () =>
  put(
    "#screen",
    document.fullscreenElement ? "⛶　Exit full screen" : "⛶　Full screen",
  );
const colors = {
  cpu: "#44ef92",
  ema: "#ff8266",
  ram: "#cd80ff",
  busy: "#39e8aa",
  rx: "#40baff",
  tx: "#ffbc5a",
  read: "#38ef97",
  write: "#ffd066",
  swap: "#ffb958",
  psi: "#ff737f",
};
const metrics = ["cpu", "ram", "busy", "rx"],
  labels = ["CPU", "Memory", "Disk", "Network"];
let channel = 0;
function value(p, k) {
  return k === "ema" ? p.ema?.cpu : p[k];
}
function graph(id, keys, list = points.slice(-60), auto = false, mini = false) {
  const el = $(id),
    w = el.clientWidth,
    h = el.clientHeight;
  if (!list.length) {
    el.width = el.width;
    return;
  }
  if ((w < 55 && !mini) || w <= 5 || !h) return;
  el.width = 2 * w;
  el.height = 2 * h;
  const c = el.getContext("2d");
  c.scale(2, 2);
  const high = auto
    ? Math.max(1, ...list.flatMap((p) => keys.map((k) => value(p, k) || 0)))
    : 100;
  const x0 = mini ? 0 : 44,
    y0 = mini ? 1 : 9,
    W = w - x0 - 5,
    H = h - y0 - (mini ? 1 : 20);
  const first = Date.parse(list[0].at),
    span = Date.parse(list.at(-1).at) - first;
  const X = (p) => x0 + W * (span > 0 ? (Date.parse(p.at) - first) / span : 1);
  c.font = "11px sans-serif";
  c.fillStyle = "#98a8b8";
  c.strokeStyle = "#ffffff18";
  c.lineWidth = 0.8;
  const ticks = H < 140 ? 2 : 4;
  for (let i = 0; i <= ticks; i++) {
    let y = y0 + (H * i) / ticks;
    c.beginPath();
    c.moveTo(x0, y);
    c.lineTo(x0 + W, y);
    c.stroke();
    if (!mini)
      c.fillText(
        auto
          ? Number((high * (1 - i / ticks)).toPrecision(3)).toLocaleString(
              "en",
              { notation: "compact" },
            )
          : 100 - (i * 100) / ticks + "%",
        1,
        y + 4,
      );
  }
  for (let i = 0; i <= W; i += W / Math.max(4, Math.round(W / 31))) {
    c.beginPath();
    c.moveTo(x0 + i, y0);
    c.lineTo(x0 + i, y0 + H);
    c.stroke();
  }
  if (!mini) {
    c.fillText(clock(list[0].at).slice(0, 8), x0, h - 2);
    c.fillText(clock(list.at(-1).at).slice(0, 8), w - 55, h - 2);
  }
  keys.forEach((k) => {
    let col = colors[k],
      line = new Path2D(),
      start = true,
      last;
    for (let p of list) {
      let v = value(p, k);
      if (v == null || v < 0) {
        start = true;
        continue;
      }
      last = [X(p), y0 + H * (1 - Math.min(v / high, 1))];
      if (start) line.moveTo(...last);
      else line.lineTo(...last);
      start = false;
    }
    if (!last) return;
    c.strokeStyle = col;
    c.lineWidth = mini ? 1.3 : 2;
    c.lineJoin = "round";
    c.shadowColor = col;
    c.shadowBlur = mini ? 2 : 5;
    c.stroke(line);
    c.shadowBlur = 0;
    if (list.every((p) => value(p, k) != null && value(p, k) >= 0)) {
      line.lineTo(x0 + W, y0 + H);
      line.lineTo(X(list[0]), y0 + H);
      let fill = c.createLinearGradient(0, y0, 0, H + y0);
      fill.addColorStop(0, col + "48");
      fill.addColorStop(1, col + "09");
      c.fillStyle = fill;
      c.fill(line);
    }
    if (!start) {
      c.fillStyle = col;
      c.beginPath();
      c.arc(...last, mini ? 1.6 : 3, 0, 7);
      c.fill();
    }
  });
  if (!mini)
    el.onmousemove = (e) => {
      const p = list.reduce((a, b) =>
        Math.abs(X(b) - e.offsetX) < Math.abs(X(a) - e.offsetX) ? b : a,
      );
      el.title =
        clock(p.at) +
        "  " +
        keys
          .map((k) => k.toUpperCase() + " " + fmt(value(p, k), auto ? "" : "%"))
          .join(" · ");
    };
}
function meter(k, n, vertical = false) {
  return (
    '<div class="led ' +
    (vertical ? "vert" : "") +
    '" style="--c:' +
    colors[k] +
    ";--v:" +
    Math.min(100, Math.max(0, n || 0)) +
    '%"><div></div></div>'
  );
}
function summary(s) {
  let swap = s.swap ? (100 * s.swapUsed) / s.swap : null;
  $("#bars").innerHTML = [
    ["CPU", "cpu", s.cpu],
    ["RAM", "ram", s.ram],
    ["Disk", "busy", s.busy],
    [
      s.gpu != null ? "GPU" : "Swap",
      s.gpu != null ? "gpu" : "swap",
      s.gpu ?? swap,
    ],
  ]
    .map(
      ([l, k, v]) =>
        '<div style="color:' +
        colors[k] +
        '">' +
        l +
        meter(k, v, true) +
        "<b>" +
        pct(v) +
        "</b></div>",
    )
    .join("");
  put("#cp", pct(s.cpu));
  put(
    "#cpnote",
    Object.keys(s.cores).length +
      " logical CPUs　·　1-min load  " +
      fmt(s.load, "", 2),
  );
  graph("#graph", ["cpu", "ema", "sys"]);
  const rankHeight = $("#hot").clientHeight,
    rowCount = Math.min(13, Math.max(1, Math.floor(rankHeight / 22) - 1));
  $("#hot").style.setProperty(
    "--row",
    Math.floor(rankHeight / (rowCount + 1)) + "px",
  );
  let hot = data.rows
    .slice()
    .sort((a, b) => b.cpu - a.cpu || b.rss - a.rss)
    .slice(0, rowCount);
  table(
    "#hot",
    ["PID", "Name", "CPU", "MiB"],
    hot.map((r) => [r.pid, r.name, pct(r.cpu), fmt(r.rss)]),
    hot.map((r) => r.key),
  );
  $("#ramlevel").innerHTML = meter("ram", s.ram, true) + pct(s.ram);
  put(
    "#rp",
    fmt((s.total - s.available) / 1024) + " / " + fmt(s.total / 1024, " GiB"),
  );
  graph("#ramplot", ["ram"]);
  $("#ramnote").innerHTML = [
    "Available  " + fmt(s.available / 1024, " GiB"),
    "Major faults  " + fmt(s.vm.pgmajfault, " /s"),
    "Swap  " + fmt(s.swapUsed, " MiB"),
  ]
    .map((x) => "<small>" + x + "</small>")
    .join("");
  const peak = Math.max(1, ...points.slice(-60).map((p) => p.rx || 0));
  $("#tiles").innerHTML = [
    [
      "Network",
      fmt(s.rx, " KiB/s"),
      "Send ↑ " + fmt(s.tx, " KiB/s"),
      "rx",
      s.rx == null ? null : (100 * s.rx) / peak,
      3,
    ],
    [
      "Disk",
      pct(s.busy),
      "Read " + fmt(s.read) + " · Write " + fmt(s.write, " MiB/s"),
      "busy",
      s.busy,
      2,
    ],
    [
      "Volume /",
      fmt(s.free, " GiB"),
      "Free out of " + fmt(s.capacity, " GiB"),
      "swap",
      s.capacity ? (100 * s.free) / s.capacity : null,
      1,
    ],
    ["PSI · CPU", pct(s.psi.cpu), "CPU wait · 10 seconds", "cpu", s.psi.cpu, 4],
    ["PSI · I/O", pct(s.psi.io), "I/O wait · 10 seconds", "psi", s.psi.io, 4],
  ]
    .map(
      ([l, v, t, k, n, i]) =>
        '<button data-ch="' +
        i +
        '" style="--c:' +
        colors[k] +
        '" title="' +
        (i === 3 ? "Receive rate relative to the last 60 samples" : t) +
        '"><div class="line">' +
        l +
        "<b>" +
        v +
        "</b></div><small>" +
        t +
        "</small>" +
        meter(k, n) +
        "</button>",
    )
    .join("");
}
document.addEventListener("click", (e) => {
  let b = e.target.closest("[data-ch]");
  if (b) {
    channel = +b.dataset.ch;
    tab(channel === 4 ? 5 : 2);
  }
});
function performancePanel(s) {
  const i = channel,
    k = metrics[i],
    col = colors[k];
  const readings = [pct(s.cpu), pct(s.ram), pct(s.busy), fmt(s.rx, " KiB/s")];
  const notes = [
    Object.keys(s.cores).length + " logical CPUs",
    fmt(s.total / 1024, " GiB"),
    s.disk.length + " devices",
    s.net.length + " interfaces",
  ];
  if (!$("#mini0"))
    $("#channels").innerHTML = metrics
      .map(
        (m, j) =>
          '<button data-ch="' +
          j +
          '" style="--c:' +
          colors[m] +
          '">' +
          icon(5 + j) +
          "<div>" +
          labels[j] +
          '<small></small></div><canvas id="mini' +
          j +
          '"></canvas></button>',
      )
      .join("");
  all("#channels button").forEach((b, j) => {
    b.classList.toggle("active", i === j);
    b.querySelector("small").textContent = readings[j] + " · " + notes[j];
    graph("#mini" + j, [metrics[j]], points.slice(-45), j === 3, true);
  });
  $("#large").style.setProperty("--c", col);
  put("#metric", labels[i]);
  put("#reading", readings[i]);
  let rate =
    i === 3
      ? (s.rx / Math.max(1, ...points.slice(-60).map((p) => p.rx || 0))) * 100
      : s[k];
  $("#scale").innerHTML = meter(k, rate);
  put(
    "#units",
    [
      "CPU · Total and EMA (orange)",
      "RAM in use",
      "Active time · Busiest disk",
      "Receive (blue) / send (orange) · KiB/s · Relative to peak receive rate over 60 samples",
    ][i],
  );
  graph(
    "#trend",
    i === 3 ? ["rx", "tx"] : i === 0 ? ["cpu", "ema"] : [k],
    points.slice(-60),
    i === 3,
  );
  $("#extra").hidden = i !== 2;
  if (i === 2) graph("#transfer", ["read", "write"], points.slice(-60), true);
  ["cores", "mem", "disks", "network"].forEach(
    (id, j) => ($("#" + id).hidden = i !== j),
  );
  $("#values").innerHTML = [
    [
      ["Processes", s.count],
      ["Threads", s.threads],
      ["1-min load", fmt(s.load)],
      ["EMA", pct(s.ema.cpu)],
    ],
    [
      ["Capacity", fmt(s.total / 1024, " GiB")],
      ["In use", fmt((s.total - s.available) / 1024, " GiB")],
      ["Available", fmt(s.available / 1024, " GiB")],
      ["PSI RAM", pct(s.psi.memory)],
    ],
    [
      ["Read", fmt(s.read, " MiB/s")],
      ["Write", fmt(s.write, " MiB/s")],
      ["PSI I/O", pct(s.psi.io)],
    ],
    [
      ["Receive", fmt(s.rx, " KiB/s")],
      ["Send", fmt(s.tx, " KiB/s")],
      ["Errors and drops", s.errors],
    ],
  ][i]
    .map(([l, v]) => "<div>" + l + "<b>" + esc(v) + "</b></div>")
    .join("");
}
function other(s) {
  if (view >= 9) return studio(s);
  if (view === 5) {
    $("#sys").innerHTML = [
      ["Operating system", s.os],
      ["Page size", s.page + " B"],
      ["Host", data.host],
      ["Kernel", s.kernel],
      ["Uptime", fmt(s.uptime / 3600, " h")],
      ["Logical CPUs", Object.keys(s.cores).length],
      ["Processes", s.count],
      ["Threads", s.threads],
      ["Zombie", s.zombies],
      ["1-min load", fmt(s.load)],
      ["Actual interval", fmt(s.elapsed_ms, " ms")],
    ]
      .map((r) => stat(...r))
      .join("");
    $("#pressure").innerHTML =
      Object.entries(s.psi)
        .map(([k, v]) => stat(k, pct(v), v))
        .join("") || "PSI unavailable";
  }
  if (view === 7) {
    let users = {};
    for (let r of data.rows) {
      let u = (users[r.uid] ??= [0, 0, 0, 0]);
      u[0]++;
      u[1] += r.threads;
      u[2] += Math.max(0, r.cpu);
      u[3] += Math.max(0, r.rss);
    }
    table(
      "#users",
      ["User", "UID", "Processes", "Threads", "CPU", "RSS (MiB)"],
      Object.entries(users).map(([uid, [n, t, c, m]]) => [
        data.rows.find((r) => String(r.uid) === uid)?.user,
        uid,
        n,
        t,
        pct(c),
        fmt(m),
      ]),
    );
  }
}
async function loadList(n) {
  const boot = n === 6,
    id = boot ? "#boot" : "#svc";
  put(id, "Loading…");
  let list = [];
  const scope = $("#serviceKind").value;
  try {
    list = await (await fetch(boot ? "startup" : scope)).json();
  } catch {
    put(id, "Could not read data.");
    return;
  }
  const filter = () => {
    if (!boot && scope !== $("#serviceKind").value) return;
    const rows = list.filter((r) =>
      r
        .join(" ")
        .toLowerCase()
        .includes($(id + "q").value.toLowerCase()),
    );
    if (!rows.length)
      return put(
        id,
        list.length
          ? "No matches."
          : boot
            ? "No XDG startup entries found."
            : "systemd data is unavailable for this session.",
      );
    table(
      id,
      boot
        ? ["Status", "Name", "Command", "Only show in", "File"]
        : ["Service", "Load", "Active", "State", "Description"],
      rows,
    );
    if (boot || scope === "personal") bindManager(id, rows, boot);
  };
  $(id + "q").oninput = filter;
  filter();
}
$("#reloadboot").onclick = () => loadList(6);
$("#reloadsvc").onclick = () => loadList(8);
window.onresize = () => {
  if (data?.now.seq) render();
};
document.addEventListener("keydown", (e) => {
  if (e.key === "Enter" && e.target.matches("tr.open")) e.target.click();
});

function closeMenu() {
  document.body.classList.remove("expanded");
  $("#menu").setAttribute("aria-expanded", "false");
}
$("#menu").onclick = () => {
  const open = document.body.classList.toggle("expanded");
  $("#menu").setAttribute("aria-expanded", String(open));
  if (open) $("nav .active").focus();
};
document.addEventListener("pointerdown", (e) => {
  if (!e.target.closest("#sidebar,#menu")) closeMenu();
});
document.addEventListener("keydown", (e) => {
  if (e.key === "Escape" && document.body.classList.contains("expanded")) {
    closeMenu();
    $("#menu").focus();
  }
});
