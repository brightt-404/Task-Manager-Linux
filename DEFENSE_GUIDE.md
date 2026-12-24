# ET4291 Linux Task Manager | 15-minute demonstration

**Opening question.** When Linux slows down, which resource is under pressure, which process might be involved, and what changes after an intervention?

| Minutes | Demonstration |
|---|---|
| 0–2 | Run bash start.sh. Explain the Linux scope. Switch between 0.5s, 1s and 2s. Check the measured interval on System, then return to 1s. |
| 2–4 | Open Performance. Explain CPU time categories, available RAM, page faults, IOPS and throughput. |
| 4–6 | Open Processes, choose Process tree and inspect one PID. Compare the scheduling, memory, thread, file and socket panels. |
| 6–8 | Start a controlled test under Diagnostics. Inspect the worker, pin it to one CPU, inspect it again and unpin. Raise nice and observe the policy. Follow it in PID monitor. |
| 8–10 | Start a fresh test if necessary. Keep the interval fixed and wait for five valid samples. Reduce load, skip two transition samples and compare the next five with the baseline. Explain work blocks as well as CPU usage. |
| 10–12 | Refresh IPC & Locks. Explain shared pipe inodes, the bounded queue and the limits of file-lock observations. An empty wait graph is a valid result. |
| 12–13 | Save a session under History, open it, replay a spike and return to live mode. Export the report separately for before/after results. |
| 13–15 | Review the limits of the experiment. Avoid terminating unrelated processes or changing real services during the demonstration. |

## Data flow

```mermaid
flowchart TD
 A["Linux counters"] --> B["C++ sampler"]
 B -->|pipe| C["Reader thread"]
 C --> D["Bounded queue, 4 samples"]
 D --> E["Analysis under RLock"]
 E --> F["History and alerts"]
 F --> G["Local dashboard"]
 G --> H{"Confirmed action?"}
 H -->|Yes| I["Validate identity and permissions"]
 I --> J["Signal process or adjust test load"]
 J --> K["Compare five samples per period"]
 E --> K
 K --> G
```

## Course connections

Page numbers refer to the supplied chapter PDFs, counting the cover. Thresholds are implementation choices.

| Chapter and pages | Connection to the application |
|---|---|
| 3, pp. 61–63 | The sampler sends BEGIN/END records over stdout. Python writes interval commands over stdin. PID and PPID describe the process tree. |
| 4, p. 57 | Linux exposes TIDs under /proc/PID/task. Threads share the process address space. The last CPU field identifies a logical CPU. |
| 5, pp. 44 and 47 | Affinity restricts eligible CPUs. Higher nice lowers relative priority for ordinary competing tasks. The kernel schedules actual execution. |
| 6, p. 35 | A reentrant lock protects shared state while the analysis thread processes samples and HTTP handlers read them. |
| 7, pp. 5–9 | When the four-slot queue fills, the producer evicts the oldest waiting packet, counts the drop and balances task_done(). A gap resets alert timers and invalidates a comparison. The separate history deque discards its oldest entry when full. |
| 8, pp. 41–42 | An edge connects a waiting PID to a blocker. Topological sorting exposes cycles. File locks only cover a subset of waits. Absence of a cycle cannot rule out all deadlocks. |
| 9, p. 89 | VmSize describes virtual memory, VmRSS resident pages, and VmPTE page table memory. Adding RSS across processes can count shared pages repeatedly. |
| 10, pp. 11 and 61–62 | Minor faults can be resolved without disk reads. Major faults require I/O. Check available RAM, swap and pressure before diagnosing memory exhaustion. |
| 11, pp. 18 and 32 | Disk statistics expose completed requests, sectors, service times and busy time. The device panel also reads the active I/O scheduler when available. |

## Calculations

Use the difference between consecutive counters and the measured elapsed time in seconds.

- **System CPU** equals 100 × (Δtotal − Δidle − Δiowait) / Δtotal. Sum the first eight /proc/stat counters through steal. Do not count guest time twice. For 1000 total ticks, 700 idle and 50 waiting, usage is 25%. This convention includes steal in the non-idle total.
- **Process CPU** equals 100 × Δ(utime + stime) / (CLK_TCK × elapsed seconds). With 100 ticks per second, 60 ticks over 0.5 seconds gives 120%. Multiple threads can use more than one logical CPU.
- **RAM usage** equals 100 × (MemTotal − MemAvailable) / MemTotal. Available memory includes reclaimable memory. Avoid adding cache and buffer counters again.
- **Disk throughput** in MiB/s equals Δsectors × 512 / (1048576 × elapsed seconds). IOPS divides completed reads and writes by elapsed seconds. Average latency divides total read and write milliseconds by completed requests. Busy percentage divides busy milliseconds by elapsed milliseconds and multiplies by 100. Overview shows the busiest device.
- **Network rates** divide byte changes by 1024 and elapsed seconds. Bridges and tunnels can double count traffic.
- **PSI some avg10** indicates the recent fraction of time when at least one task stalled on a resource. High utilization and waiting measure different things.
- **Package power** divides the energy change in microjoules by one million and by elapsed seconds. This excludes other parts of the machine.

## Analysis and limitations

At a one-second interval, an EMA of 40% followed by a raw sample of 100% produces 58% using 0.3 × 100 + 0.7 × 40. System CPU pressure is flagged when EMA reaches 88% or CPU PSI reaches 20% for three seconds of sampled evidence. Five healthy seconds clear the alert. Each decision occurs at the next sample boundary. EMA uses decay 0.7 raised to elapsed seconds.

A heap selects five candidates for analysis in O(n log 5). The dashboard sorts separately and displays up to 13 rows. Candidates are leads for investigation. Iterative tree traversal uses a stack and visited set. Pairing PID with start time prevents mixing samples after PID reuse.

RSS regression uses 10–30 observations. A slope of at least 1 MiB/s and R² of at least 0.85 flags sustained growth. Legitimate loading can produce similar patterns.

The worker emits cumulative block counts with monotonic timestamps. Divide the sum of block deltas by the sum of measured durations. Never reuse a stale interval. The single-thread test drops from about 82 to 20 busy milliseconds per 100 ms cycle. CPU and completed work can both fall. This demonstrates load reduction without proving better throughput. A change from 80% to 20% is −60 percentage points. An exited process is not assigned a zero CPU measurement. Repeat under comparable conditions and compare medians across runs.
