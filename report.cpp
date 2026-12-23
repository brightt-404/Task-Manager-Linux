#include "linux_api.hpp"
void generateSystemSummaryReport() {
  // ==================================================
  // 1. SYSTEM CPU
  // ==================================================

  double systemCpu = getCpuUsage();

  // ==================================================
  // 2. MEMORY
  // ==================================================

  long long memTotal = 0;
  long long memAvailable = 0;

  long long swapTotal = 0;
  long long swapFree = 0;

  getMemoryInfo(memTotal, memAvailable, swapTotal, swapFree);

  long long ramUsed = memTotal - memAvailable;

  long long swapUsed = swapTotal - swapFree;

  double ramPercent = 0.0;

  if (memTotal > 0) {
    ramPercent = 100.0 * ramUsed / memTotal;
  }

  double swapPercent = 0.0;

  if (swapTotal > 0) {
    swapPercent = 100.0 * swapUsed / swapTotal;
  }

  double ramUsedGB = ramUsed / 1024.0 / 1024.0;

  double ramTotalGB = memTotal / 1024.0 / 1024.0;

  double swapUsedGB = swapUsed / 1024.0 / 1024.0;

  double swapTotalGB = swapTotal / 1024.0 / 1024.0;

  // ==================================================
  // 3. LOAD + UPTIME
  // ==================================================

  double load1 = 0.0;
  double load5 = 0.0;
  double load15 = 0.0;

  getLoadAverage(load1, load5, load15);

  string uptime = getUptime();

  // ==================================================
  // 4. PROCESS SNAPSHOT
  // ==================================================

  vector<ProcessInfo> snapshot = collectProcessSnapshot();

  vector<ProcessInfo> topCpu = snapshot;

  vector<ProcessInfo> topMemory = snapshot;

  // ==================================================
  // SORT TOP CPU
  // ==================================================

  sort(topCpu.begin(), topCpu.end(),
       [](const ProcessInfo &a, const ProcessInfo &b) {
         if (a.cpuPercent != b.cpuPercent) {
           return a.cpuPercent > b.cpuPercent;
         }

         return a.pid < b.pid;
       });

  // ==================================================
  // SORT TOP MEMORY
  // ==================================================

  sort(topMemory.begin(), topMemory.end(),
       [](const ProcessInfo &a, const ProcessInfo &b) {
         if (a.memPercent != b.memPercent) {
           return a.memPercent > b.memPercent;
         }

         return a.pid < b.pid;
       });

  size_t topCpuCount = topCpu.size() < 5 ? topCpu.size() : 5;

  size_t topMemoryCount = topMemory.size() < 5 ? topMemory.size() : 5;

  // ==================================================
  // 5. FILE NAME
  // ==================================================

  string filename = "taskmanager_summary_report.txt";

  ofstream reportFile(filename);

  if (!reportFile.is_open()) {
    cout << "Unable to create summary report." << endl;

    writeLog("SUMMARY_REPORT", "FAILED", "Cannot create report file");

    return;
  }

  // ==================================================
  // 6. HELPER TO WRITE SAME REPORT TO cout AND FILE
  // ==================================================

  auto writeReport = [&](ostream &output) {
    output << fixed << setprecision(2);

    output << "============================================================"
           << endl;

    output << "              LINUX TASK MANAGER SUMMARY REPORT" << endl;

    output << "============================================================"
           << endl;

    output << "Generated At       : " << getCurrentTimestamp() << endl;

    output << "Uptime             : " << uptime << endl;

    output << "Total Processes    : " << snapshot.size() << endl;

    output << endl;

    output << "---------------- SYSTEM RESOURCES ----------------" << endl;

    output << "CPU Usage          : " << systemCpu << "%" << endl;

    output << "RAM Usage          : " << ramPercent << "%"
           << " (" << ramUsedGB << " / " << ramTotalGB << " GiB)" << endl;

    output << "Swap Usage         : " << swapPercent << "%"
           << " (" << swapUsedGB << " / " << swapTotalGB << " GiB)" << endl;

    output << "Load Average       : " << load1 << " " << load5 << " " << load15
           << endl;

    // ==================================================
    // TOP CPU
    // ==================================================

    output << endl;

    output << "---------------- TOP 5 CPU PROCESSES ----------------" << endl;

    output << left << setw(10) << "PID"

           << setw(25) << "NAME"

           << setw(12) << "CPU%"

           << setw(12) << "MEM%"

           << endl;

    for (size_t i = 0; i < topCpuCount; i++) {
      const ProcessInfo &process = topCpu[i];

      output << left

             << setw(10) << process.pid

             << setw(25) << process.name.substr(0, 24)

             << setw(12) << process.cpuPercent

             << setw(12) << process.memPercent

             << endl;
    }

    // ==================================================
    // TOP MEMORY
    // ==================================================

    output << endl;

    output << "--------------- TOP 5 MEMORY PROCESSES ---------------" << endl;

    output << left << setw(10) << "PID"

           << setw(25) << "NAME"

           << setw(12) << "MEM%"

           << setw(15) << "RAM(KB)"

           << endl;

    for (size_t i = 0; i < topMemoryCount; i++) {
      const ProcessInfo &process = topMemory[i];

      output << left

             << setw(10) << process.pid

             << setw(25) << process.name.substr(0, 24)

             << setw(12) << process.memPercent

             << setw(15) << process.ramKB

             << endl;
    }

    // ==================================================
    // ALERT SUMMARY
    // ==================================================

    output << endl;

    output << "---------------- RESOURCE ALERTS ----------------" << endl;

    output << "Alerts stored      : " << resourceAlertHistory.size() << endl;

    if (!resourceAlertHistory.empty()) {
      output << endl;

      output << "Latest Alerts:" << endl;

      size_t startIndex = 0;

      if (resourceAlertHistory.size() > 10) {
        startIndex = resourceAlertHistory.size() - 10;
      }

      for (size_t i = startIndex;

           i < resourceAlertHistory.size();

           i++) {
        const ResourceAlert &alert = resourceAlertHistory[i];

        output << "[" << alert.timestamp << "] "

               << alert.resource

               << " | PID=" << alert.pid

               << " | Name=" << alert.processName

               << " | Value=" << alert.value

               << "% | Threshold=" << alert.threshold

               << "%" << endl;
      }
    }

    output << "============================================================"
           << endl;
  };

  // ==================================================
  // 7. DISPLAY REPORT
  // ==================================================

  cout << endl;

  writeReport(cout);

  // ==================================================
  // 8. SAVE REPORT TO FILE
  // ==================================================

  writeReport(reportFile);

  reportFile.close();

  cout << endl;

  cout << "Summary report saved successfully." << endl;

  cout << "File: " << filename << endl;

  // ==================================================
  // 9. LOG
  // ==================================================

  writeLog("SUMMARY_REPORT", "SUCCESS",
           "File=" + filename + " Processes=" + to_string(snapshot.size()) +
               " Alerts=" + to_string(resourceAlertHistory.size()));
}

// =====================================================================
// V16: ADVANCED LINUX MONITORING (38-47)
// =====================================================================
namespace et {
void incident() {
  ifstream f("session.csv");
  string line;
  getline(f, line);
  deque<string> buffer;
  vector<string> saved;
  double maxcpu = 0, maxram = 0;
  int n = 0, remaining = 0, events = 0;
  bool last = false;
  while (getline(f, line)) {
    string raw = line;
    replace(line.begin(), line.end(), ',', ' ');
    istringstream r(line);
    int i, p, c, m;
    double x, y, a, b, d, u;
    if (!(r >> i >> x >> y >> a >> b >> d >> p >> u >> c >> m))
      continue;
    maxcpu = max(maxcpu, x);
    maxram = max(maxram, y);
    n++;
    if ((c || m) && !last) {
      events++;
      if (events == 1) {
        saved.assign(buffer.begin(), buffer.end());
        remaining = 31;
      }
    }
    if (remaining > 0) {
      saved.push_back(raw);
      remaining--;
    }
    last = c || m;
    buffer.push_back(raw);
    if (buffer.size() > 30)
      buffer.pop_front();
  }
  if (!n)
    throw runtime_error("No session available");
  ofstream out("incident.md");
  if (!out)
    throw runtime_error("Cannot write report");
  out << "# ET4291 · Session\n\n"
      << n << " samples. Peak CPU " << maxcpu << "%, peak RAM " << maxram
      << "%. Alert episodes " << events << ".\n\n";
  if (events) {
    out << "## Window ±30 samples around first event (if available)\n\n```csv\n";
    for (auto &s : saved)
      out << s << "\n";
    out << "```\n";
  }
  cout << "Wrote incident.md, episodes " << events << "\n";
}
} // namespace et
