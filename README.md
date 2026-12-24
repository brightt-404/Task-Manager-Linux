# ET4291 Linux Task Manager

A local process and resource monitor for Ubuntu and Ubuntu on WSL. The C++17 sampler reads Linux counters. Python analyzes the samples and serves the English dashboard on loopback. The web client runs in a modern browser without external libraries.

## Start on Ubuntu

Extract ET4291.zip. In the directory containing Makefile, run the following command as a regular user.

```bash
bash start.sh
```

You need Python 3.9 or newer, GNU Make and a C++17 compiler with filesystem support. On Ubuntu, install missing tools with `sudo apt update && sudo apt install -y build-essential python3`. Do not run the dashboard as root.

## Start on Windows with Ubuntu WSL

For a first installation with the archive at E:\ET4291.zip, run this in Ubuntu. Back up an existing ET4291 directory before extracting another copy into it.

```bash
python3 -m zipfile -e /mnt/e/ET4291.zip ~/ && cd ~/ET4291 && bash start.sh
```

For later runs use `cd ~/ET4291 && bash start.sh`. To view the code in VS Code with the WSL extension, run `cd ~/ET4291 && code .` and use `bash start.sh` in the integrated Ubuntu terminal.

Alternatively, extract the archive on Windows and launch Start_ET4291.cmd. This launcher expects a distribution named Ubuntu. It copies the project to ~/ET4291 on first use and reuses the existing copy afterward.

Keep the terminal open. If the browser does not open automatically, paste the entire printed URL including its random path into your browser. Do not share the URL. Press Ctrl+C in the terminal to stop the server and sampler. Closing the browser alone leaves the sampler running.

## Sampling

| Interval | Frequency | Approximate duration of 600 samples |
|---|---:|---:|
| 0.5s | 2 Hz | 5 min |
| 1s (default) | 1 Hz | 10 min |
| 2s | 0.5 Hz | 20 min |

The interval controls the C++ sampler for every window connected to this server. Changing it does not reset the counters. Rates use measured elapsed time. See System for the measured interval or export CSV for period_ms and elapsed_ms. Interval changes are locked during comparisons. The overview and performance charts show up to 60 samples.

## Dashboard

- **Overview** shows recent CPU and memory activity, top processes, device usage and pressure. Select a process for details.
- **Performance** shows CPU time categories and per-core load, memory statistics, swap, block devices and network interfaces.
- **Processes** supports filtering, sorting, freezing and tree navigation. Inspect scheduling, memory, up to 256 threads, up to 256 file descriptors and matching TCP/UDP sockets. Select a row to open **Process Explorer**. The CPU and RSS charts retain 60 observations while open. Memory reads PSS and estimates USS from private clean + dirty pages on demand. The thread tab needs two observations with matching TID and start time to show CPU. I/O and file lock waits have separate tabs. Select Monitor PID to keep tracking after closing the dialog. Scheduling changes are confined to the built-in test worker.
- **System** shows Linux kernel information, uptime, load and pressure. WSL counters describe the Linux environment. Hardware, pressure or service data may be unavailable. A dash denotes a missing reading.
- **Startup apps** reads XDG entries. Only personal files owned by the current user may be changed. Review Exec before enabling an entry. The original is backed up to a hidden .et4291-*.bak file in the same directory. Restore the matching backup under the original .desktop name if needed.
- **Users** groups processes by UID. Shared pages can appear in multiple RSS totals.
- **Services** lists system services read-only. User session mode supports start, stop and restart for loaded user services when a systemd user manager is available. Avoid interrupting your desktop session.
- **Hardware** reads available frequency, temperature, powercap and GPU counters. CPU package power requires consecutive energy readings. A sensor may be absent or restricted.
- **IPC & Locks** displays shared pipes and visible file-lock dependencies. Refresh to rescan. Cycles require investigation. The live pipeline reports queue depth, drops, scan time, queue delay, lock wait, analysis time and sample age. The oldest waiting packet is discarded when all four slots are occupied. A gap cancels an active comparison.
- **PID monitor** keeps 60 samples for one selected process per server. The event list keeps up to 80 changes. Short-lived tasks may escape sampling.
- **Diagnostics** offers alerts, a 90-second test workload, affinity and nice controls for that test, and before/after comparisons. Process control uses pidfd where supported. The app excludes protected processes and checks ownership. Pause may hold locks. Resume a paused process before closing the app. Termination may lose unsaved work.
- **History** retains up to 600 samples and 100 events in memory. Save session JSON creates ET4291-Session.json for replay. Export report creates ET4291.json with the current snapshot and events. CSV exports live measurements. Review host and process names before sharing files. Replay accepts ET4291-4 sessions up to 4 MB. Other pages remain live.

## Verification and source map

After building, run these optional checks in the directory containing the taskmanager binary.

```sh
python3 check_work.py
python3 benchmark_monitor.py --frames 1000
```

The first check generates CPU load using only the built-in worker. It tests 500, 1000 and 2000 ms periods and expects lower throughput at lower duty on an otherwise lightly loaded machine. The second measures sampler and engine overhead on the live host for 12 seconds, then replays synthetic PID records with serial and queued analysis. Replay uses blocking submission to ensure equal workloads. See ET4291_Bao_Cao.md for scope and example results.


Run `make -j2 test && python3 check_interval.py`. This runs C++ checks, a live smoke test, Python tests and a timing check. Service calls use mocks in tests. Startup changes are tested in a temporary directory. Some tests require a regular user and kernel pidfd support.

Use `make run` for the separate terminal interface. Its session.csv and independent menu settings are separate from the dashboard history. Run `make clean` to remove compiled files.

The main files are sampler.cpp for sampling, engine.py for analysis, observe.py for process and hardware details, inventory.py for XDG and systemd, dashboard.py for the HTTP server, and dashboard.html, ui.css, app.js and studio.js for presentation. See DEFENSE_GUIDE.md for formulas, course references and the presentation plan.
