// ET4291 V4 · All measurements use the same sample stream as the overview.
Object.assign(colors, {
  temp: "#ff9a55",
  power: "#ffcf68",
  ghz: "#57beff",
  gpu: "#d68aff",
  rss: "#d68aff",
  sys: "#50bfff",
});
async function send(op, key) {
  try {
    const r = await fetch("action", {
      method: "POST",
      headers: { "X-ET4291": "local" },
      body: JSON.stringify({ op, key }),
    });
    const v = await r.json();
    if (!r.ok) throw Error(v.error || "Action failed");
    return true;
  } catch (e) {
    alert(e.message);
    return false;
  }
}
function extras(s) {
  const parts = [
    ["User + Nice", "usr", "#42d7ff"],
    ["System + IRQ", "sys", "#ff9663"],
    ["Idle", "idle", "#8d9cb5"],
    ["I/O wait", "wait", "#c48bff"],
    ["Steal", "steal", "#ff6477"],
  ];
  $("#breakdown").hidden = channel !== 0;
  $("#breakdown").innerHTML =
    '<div class="stack">' +
    parts
      .map(
        ([l, k, c]) =>
          '<span style="background:' +
          c +
          ";width:" +
          (s[k] || 0) +
          '%"></span>',
      )
      .join("") +
    '</div><div class="parts">' +
    parts
      .map(
        ([l, k, c]) =>
          '<span style="color:' + c + '">● ' + l + " " + pct(s[k]) + "</span>",
      )
      .join("") +
    "</div>";
  $("#hardwareDisk").hidden = channel !== 2;
  if (channel === 2)
    table(
      "#hardwareDisk",
      ["Disk", "Model", "Media", "GiB", "I/O scheduler", "Block (B)"],
      s.devices || [],
    );
}
function worker(s) {
  $("#tune").hidden = !data.demo;
  if (!data.demo) return;
  const p = data.rows.find((r) => r.key === data.demo);
  put(
    "#workerStats",
    "PID " +
      data.demo.split("-")[0] +
      "　·　CPU " +
      pct(p?.cpu) +
      "　·　RSS " +
      fmt(p?.rss, " MiB"),
  );
  for (const b of all("#tune button")) b.disabled = !!data.pending;
}
for (let op of ["pin", "unpin", "nice"])
  $("#" + op).onclick = () => send(op, data.demo);
$("#demoDetail").onclick = () => inspect(data.demo);
function detailPanel(d, key) {
  const tabs = ["scheduler", "pages", "tids", "files", "sockets"];
  function show(i) {
    tabs.forEach((name, j) => {
      $("#" + name).hidden = i !== j;
      all("#detailTabs button")[j].setAttribute(
        "aria-pressed",
        String(i === j),
      );
    });
    put(
      "#snapTime",
      [
        "Main thread · Cumulative schedstat. Wait time depends on kernel configuration.",
        "VmSize is virtual memory. VmRSS is resident memory. Linux reports KiB as kB in /proc.",
        "Up to 256 threads. Last CPU is a logical processor ID.",
        "Up to 256 readable descriptors. Flags are octal.",
        "TCP and UDP sockets visible when this panel opened.",
      ][i],
    );
  }
  tabs.forEach(
    (name, i) => (all("#detailTabs button")[i].onclick = () => show(i)),
  );
  $("#scheduler").innerHTML = [
    ["Policy", d.policy],
    ["Nice", d.nice],
    ["Priority (stat)", d.priority],
    ["Allowed CPUs", d.affinity],
    ["Last CPU", d.lastcpu],
    ["Wait channel", d.wait === "0" ? "—" : d.wait],
    ["CPU time", fmt(+d.sched[0] / 1e6, " ms")],
    ["Run queue wait", fmt(+d.sched[1] / 1e6, " ms")],
    ["Times scheduled", d.sched[2]],
    ["Voluntary switches", d.memory.voluntary_ctxt_switches],
    ["Involuntary switches", d.memory.nonvoluntary_ctxt_switches],
  ]
    .map((x) => stat(...x))
    .join("");
  $("#pages").innerHTML = Object.entries(d.memory)
    .slice(0, 8)
    .concat([
      ["Minor faults", d.minor],
      ["Major faults", d.major],
    ])
    .map((x) => stat(...x))
    .join("");
  if (d.sockets.length)
    table("#sockets", ["FD", "Type", "Local", "Remote", "State"], d.sockets);
  else put("#sockets", "No readable TCP or UDP sockets.");
  if (d.files.length)
    table("#files", ["FD", "Target", "Offset", "Flags"], d.files);
  else put("#files", "No readable file descriptors.");
  $("#track").onclick = async () => {
    if (await send("track", key)) {
      $("#drawer").close();
      data.trace = [];
      data.tracked = key;
      tab(11);
    }
  };
  show(0);
}
let sensor = "ghz";
const measures = [
  ["ghz", "CPU frequency", " GHz"],
  ["temp", "Hottest sensor", " °C"],
  ["power", "CPU package", " W"],
  ["gpu", "GPU usage", "%"],
];
function studio(s) {
  if (view === 9) {
    put("#model", s.model);
    if (!$("#sensors button"))
      for (const [k, l] of measures) {
        const b = document.createElement("button");
        b.style.setProperty("--accent", colors[k]);
        b.onclick = () => {
          sensor = k;
          studio(data.now);
        };
        $("#sensors").append(b);
      }
    measures.forEach(([k, l, u], j) => {
      const b = all("#sensors button")[j];
      b.setAttribute("aria-pressed", String(k === sensor));
      const pair = s.ranges[k];
      b.innerHTML =
        l +
        "<strong>" +
        fmt(s[k], u, 2) +
        "</strong><small>" +
        (pair
          ? "Min " + fmt(pair[0], "", 2) + " · Max " + fmt(pair[1], "", 2)
          : "Unavailable") +
        "</small>";
      if (sensor === k) {
        put("#sensorUnit", l + " · " + u + "　/　60 samples");
        put(
          "#sensorHint",
          s[k] == null
            ? "No reading from " +
                {
                  ghz: "/proc/cpuinfo or cpufreq",
                  temp: "hwmon / thermal",
                  gpu: "DRM gpu_busy_percent",
                  power: "powercap (two valid readings required)",
                }[k] +
                ". Check device support, WSL and permissions."
            : {
                ghz: "Mean reported CPU frequency or CPU0 cpufreq.",
                temp: "Highest available sensor reading, including storage devices.",
                power: "CPU package energy change divided by elapsed time.",
                gpu: "Highest usage among supported DRM devices.",
              }[k],
        );
        graph("#sensorChart", [k], points.slice(-60), k !== "gpu");
      }
    });
    if (s.sensors.length) table("#temperatures", ["Sensor", "°C"], s.sensors);
    else put("#temperatures", "No temperature sensor available.");
  }
  if (view === 10)
    put(
      "#queue",
      "C++ → pipe → reader thread → queue " +
        s.queued +
        "/4 samples → analysis thread → buffer " +
        points.length +
        "/600 samples. An RLock protects shared state.",
    );
  if (view === 11) {
    const p = data.rows.find((r) => r.key === data.tracked),
      list = data.trace;
    put(
      "#followTitle",
      data.tracked
        ? (p?.name || "Process exited") + " · PID " + data.tracked.split("-")[0]
        : "Monitor a process",
    );
    put(
      "#trackInfo",
      p
        ? "CPU " +
            pct(p.cpu) +
            "　·　RSS " +
            fmt(p.rss, " MiB") +
            "　·　Read " +
            fmt(p.read, " KiB/s") +
            "　·　Write " +
            fmt(p.write, " KiB/s") +
            "　·　" +
            p.threads +
            " threads"
        : data.tracked
          ? "Previous samples retained. Process identity includes start time."
          : "Open a process in Processes and select Monitor PID.",
    );
    $("#tracePlots").hidden = !list.length;
    $("#stopTrace").disabled = !data.tracked;
    if (list.length) {
      graph("#tcp", ["cpu"], list, true);
      graph("#trss", ["rss"], list, true);
    }
    put(
      "#stateCounts",
      "State　·　" +
        Object.entries(s.states)
          .map(([k, n]) => k + " " + n)
          .join("　"),
    );
    if (data.changes.length)
      table("#changes", ["Time", "Event", "PID", "Name"], data.changes);
    else put("#changes", "No changes yet.");
  }
}
$("#pick").onclick = () => tab(1);
$("#stopTrace").onclick = async () => {
  if (await send("track", "")) {
    data.tracked = null;
    data.trace = [];
    studio(data.now);
  }
};
async function scanIPC() {
  put("#locks", "Loading…");
  try {
    const a = await (await fetch("ipc")).json();
    put(
      "#locks",
      (a.held == null
        ? "Lock data unavailable"
        : a.held +
          " locks with known PIDs · " +
          a.edges.length +
          " wait edges") +
        (a.cycle.length
          ? " · Cycle detected " + a.cycle.join(" → ")
          : a.held == null
            ? ""
            : " · No cycle observed"),
    );
    table(
      "#edges",
      [
        "Waiting PID",
        "Blocking PID",
        "Type",
        "Mode",
        "Device / inode",
        "Start",
        "End",
      ],
      a.edges,
    );
    if (a.pipes.length) table("#pipes", ["Pipe", "Holder PIDs"], a.pipes);
    else put("#pipes", "No shared pipes observed.");
  } catch {
    put("#locks", "IPC data unavailable.");
  }
}
$("#scan").onclick = scanIPC;
$("#serviceKind").onchange = () => loadList(8);
function bindManager(id, rows, boot) {
  all(id + " tbody tr").forEach((tr, i) => {
    tr.tabIndex = 0;
    tr.className = "open";
    tr.onkeydown = (e) => {
      if (e.key === "Enter") tr.click();
    };
    tr.onclick = () => {
      const row = rows[i],
        name = boot ? row[4].split("/").pop() : row[0];
      put("#manageName", name);
      put(
        "#manageText",
        boot
          ? "Change this personal startup entry for the next login. Review the command before enabling it. " +
              row[2]
          : "Changing a user service may interrupt your session or cause loss of unsaved work.",
      );
      const box = $("#manageActions");
      box.replaceChildren();
      for (const [op, label] of [
        ...(boot
          ? [row[0] === "Enabled" ? ["off", "Disable"] : ["on", "Enable"]]
          : [
              ["start", "Start"],
              ["stop", "Stop"],
              ["restart", "Restart"],
            ]),
        ["", "Close"],
      ]) {
        const b = document.createElement("button");
        b.textContent = label;
        b.onclick = async () => {
          if (!op) {
            $("#manage").close();
            return;
          }
          if (!confirm(label + " " + name + "?")) return;
          b.disabled = true;
          if (await send(boot ? "startup" : "service", [name, op])) {
            $("#manage").close();
            loadList(boot ? 6 : 8);
          }
          b.disabled = false;
        };
        box.append(b);
      }
      $("#manage").showModal();
    };
  });
}
// Imported recordings remain separate from live process controls.
let recording = null,
  player = null;
function stopReplay() {
  clearTimeout(player);
  player = null;
  put("#play", "Replay");
}
function timeline(list) {
  const index = +$("#moment").value;
  graph("#long", ["cpu", "ram"], list);
  if (!list[index] || list.length < 2) return;
  const el = $("#long"),
    ctx = el.getContext("2d");
  const t = Date.parse(list[0].at),
    span = Date.parse(list.at(-1).at) - t;
  const x =
    44 +
    (el.clientWidth - 49) *
      (span > 0
        ? (Date.parse(list[index].at) - t) / span
        : index / (list.length - 1));
  ctx.save();
  ctx.setLineDash([4, 4]);
  ctx.strokeStyle = "#d0e7ff";
  ctx.lineWidth = 1.3;
  ctx.beginPath();
  ctx.moveTo(x, 9);
  ctx.lineTo(x, el.clientHeight - 20);
  ctx.stroke();
  ctx.restore();
}
function historyPanel() {
  const list = recording || points;

  $("#moment").max = Math.max(0, list.length - 1);
  if (!cursor) $("#moment").value = list.length - 1;
  timeline(list);
  past();
  put(
    "#mode",
    (recording ? "Recording" : "Live") + " · " + list.length + " samples",
  );
  $("#events").innerHTML = recording
    ? "<p>Recordings include graphs and top CPU processes. Other pages remain live.</p>"
    : data.history.map(renderEvent).join("") || "<p>No events yet.</p>";
  $("#csv").disabled = !!recording;
}
function compact(list) {
  if (!Array.isArray(list) || !list.length || list.length > 600) throw Error();
  return list.map((p, i) => {
    if (
      typeof p.at !== "string" ||
      !Number.isFinite(Date.parse(p.at)) ||
      (i && Date.parse(p.at) < Date.parse(list[i - 1].at)) ||
      ![p.cpu, p.ram].every(
        (x) => x === null || (Number.isFinite(x) && x >= 0 && x <= 100),
      ) ||
      !Array.isArray(p.alerts) ||
      !p.alerts.every((x) => typeof x === "string") ||
      !Array.isArray(p.top) ||
      !p.top.every(
        (a) =>
          Array.isArray(a) &&
          Number.isInteger(a[0]) &&
          typeof a[1] === "string",
      )
    )
      throw Error();
    return {
      at: p.at,
      cpu: p.cpu,
      ram: p.ram,
      alerts: p.alerts,
      top: p.top.map((a) => a.slice(0, 3)),
    };
  });
}
$("#record").onclick = () =>
  save(
    "ET4291-Session.json",
    JSON.stringify({
      format: "ET4291-4",
      samples: compact(recording || points),
    }),
  );
$("#openRecord").onclick = () => $("#file").click();
$("#file").onchange = async (e) => {
  try {
    const f = e.target.files[0];
    if (!f) return;
    if (f.size > 4e6) throw Error();
    const v = JSON.parse(await f.text());
    if (v.format !== "ET4291-4") throw Error();
    const list = compact(v.samples);
    stopReplay();
    recording = list;
    cursor = true;
    $("#moment").value = 0;
    historyPanel();
  } catch {
    alert("Select a valid ET4291 recording up to 4 MB.");
  } finally {
    e.target.value = "";
  }
};
$("#live").onclick = () => {
  stopReplay();
  recording = null;
  cursor = null;
  historyPanel();
};
$("#play").onclick = () => {
  if (player) return stopReplay();
  if (!points.length) return;
  recording ??= compact(points);
  cursor = true;
  put("#play", "Pause");
  const el = $("#moment");
  if (+el.value >= recording.length - 1) el.value = 0;
  function tick() {
    historyPanel();
    const i = +el.value;
    if (i >= recording.length - 1) return stopReplay();
    player = setTimeout(
      () => {
        el.value = i + 1;
        tick();
      },
      Math.max(
        80,
        Math.min(
          2500,
          Date.parse(recording[i + 1].at) - Date.parse(recording[i].at),
        ),
      ),
    );
  }
  tick();
};
