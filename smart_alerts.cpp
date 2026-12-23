#include "linux_api.hpp"
vector<ResourceAlert> resourceAlertHistory;

// ======================================================
// V15: SAFE DOUBLE INPUT
// ======================================================

bool parseDoubleInRange(const string &text, double minValue, double maxValue,
                        double &result) {
  if (text.empty()) {
    return false;
  }

  istringstream input(text);

  double value;

  char extra;

  if (!(input >> value)) {
    return false;
  }

  if (input >> extra) {
    return false;
  }

  if (value < minValue || value > maxValue) {
    return false;
  }

  result = value;

  return true;
}

// ======================================================
// V15: ADD RESOURCE ALERT
// ======================================================

void addResourceAlert(const ProcessInfo &process, const string &resource,
                      double value, double threshold) {
  ResourceAlert alert;

  alert.timestamp = getCurrentTimestamp();

  alert.pid = process.pid;

  alert.processName = process.name;

  alert.resource = resource;

  alert.value = value;

  alert.threshold = threshold;

  resourceAlertHistory.push_back(alert);

  writeLog("RESOURCE_ALERT", "WARNING",
           "PID=" + to_string(process.pid) + " Name=" + process.name +
               " Resource=" + resource + " Value=" + to_string(value) +
               " Threshold=" + to_string(threshold));
}

// ======================================================
// V15.1: MONITOR RESOURCE ALERTS
// ======================================================

void monitorResourceAlerts() {
  string cpuThresholdText;
  string memoryThresholdText;

  string scanCountText;
  string intervalText;

  cout << endl;

  cout << "Enter CPU threshold (%): ";

  cin >> cpuThresholdText;

  // ==================================================

  // ==================================================

  unsigned int cpuCount = thread::hardware_concurrency();

  if (cpuCount == 0) {
    cpuCount = 1;
  }

  double maxCpuThreshold = 100.0 * cpuCount;

  double cpuThreshold = 0.0;

  if (!parseDoubleInRange(cpuThresholdText, 0.01, maxCpuThreshold,
                          cpuThreshold)) {
    cout << "Invalid CPU threshold." << endl;

    cout << "Valid range: 0.01 to " << maxCpuThreshold << "%" << endl;

    writeLog("RESOURCE_MONITOR", "FAILED",
             "Invalid CPU threshold: " + cpuThresholdText);

    return;
  }

  // ==================================================
  // MEMORY THRESHOLD
  // ==================================================

  cout << "Enter memory threshold (%): ";

  cin >> memoryThresholdText;

  double memoryThreshold = 0.0;

  if (!parseDoubleInRange(memoryThresholdText, 0.01, 100.0, memoryThreshold)) {
    cout << "Invalid memory threshold." << endl;

    cout << "Valid range: 0.01 to 100%" << endl;

    writeLog("RESOURCE_MONITOR", "FAILED",
             "Invalid memory threshold: " + memoryThresholdText);

    return;
  }

  // ==================================================
  // NUMBER OF SCANS
  // ==================================================

  cout << "Enter number of scans: ";

  cin >> scanCountText;

  int scanCount = 0;

  if (!parsePositiveInteger(scanCountText, scanCount)) {
    cout << "Invalid scan count." << endl;

    writeLog("RESOURCE_MONITOR", "FAILED",
             "Invalid scan count: " + scanCountText);

    return;
  }

  if (scanCount > 1000) {
    cout << "Maximum number of scans is 1000." << endl;

    return;
  }

  // ==================================================
  // INTERVAL
  // ==================================================

  cout << "Enter interval in seconds: ";

  cin >> intervalText;

  int intervalSeconds = 0;

  if (!parsePositiveInteger(intervalText, intervalSeconds)) {
    cout << "Invalid interval." << endl;

    writeLog("RESOURCE_MONITOR", "FAILED", "Invalid interval: " + intervalText);

    return;
  }

  if (intervalSeconds > 3600) {
    cout << "Maximum interval is 3600 seconds." << endl;

    return;
  }

  // ==================================================
  // MONITOR INFORMATION
  // ==================================================

  cout << endl;

  cout << "============================================================"
       << endl;

  cout << "                 RESOURCE ALERT MONITOR" << endl;

  cout << "============================================================"
       << endl;

  cout << "CPU Threshold     : " << fixed << setprecision(2) << cpuThreshold
       << "%" << endl;

  cout << "Memory Threshold  : " << memoryThreshold << "%" << endl;

  cout << "Scans             : " << scanCount << endl;

  cout << "Interval          : " << intervalSeconds << " second(s)" << endl;

  cout << "============================================================"
       << endl;

  writeLog("RESOURCE_MONITOR", "START",
           "CPU=" + to_string(cpuThreshold) + "% MEM=" +
               to_string(memoryThreshold) + "% Scans=" + to_string(scanCount));

  int totalAlertsThisSession = 0;

  // ==================================================
  // MONITOR LOOP
  // ==================================================

  for (int scan = 1; scan <= scanCount; scan++) {
    auto cycleStart = chrono::steady_clock::now();

    vector<ProcessInfo> snapshot = collectProcessSnapshot();

    int alertsThisScan = 0;

    cout << endl;

    cout << "---------------- SCAN " << scan << " / " << scanCount
         << " ----------------" << endl;

    cout << "Time: " << getCurrentTimestamp() << endl;

    // ==================================================
    // CHECK ALL PROCESSES
    // ==================================================

    for (const auto &process : snapshot) {
      // ==============================================
      // CPU ALERT
      // ==============================================

      if (process.cpuPercent >= cpuThreshold) {
        cout << "[WARNING] CPU"
             << " | PID: " << process.pid << " | Name: " << process.name
             << " | CPU: " << fixed << setprecision(2) << process.cpuPercent
             << "%"
             << " | Threshold: " << cpuThreshold << "%" << endl;

        addResourceAlert(process, "CPU", process.cpuPercent, cpuThreshold);

        alertsThisScan++;

        totalAlertsThisSession++;
      }

      // ==============================================
      // MEMORY ALERT
      // ==============================================

      if (process.memPercent >= memoryThreshold) {
        cout << "[WARNING] MEMORY"
             << " | PID: " << process.pid << " | Name: " << process.name
             << " | MEM: " << fixed << setprecision(2) << process.memPercent
             << "%"
             << " | Threshold: " << memoryThreshold << "%" << endl;

        addResourceAlert(process, "MEMORY", process.memPercent,
                         memoryThreshold);

        alertsThisScan++;

        totalAlertsThisSession++;
      }
    }

    // ==================================================
    // NO ALERT
    // ==================================================

    if (alertsThisScan == 0) {
      cout << "No process exceeded the configured thresholds." << endl;
    }

    cout << "Alerts in this scan: " << alertsThisScan << endl;

    // ==================================================
    // WAIT UNTIL NEXT SCAN
    // ==================================================

    if (scan < scanCount) {
      auto cycleEnd = chrono::steady_clock::now();

      auto elapsed =
          chrono::duration_cast<chrono::milliseconds>(cycleEnd - cycleStart);

      long long desiredMs = static_cast<long long>(intervalSeconds) * 1000;

      if (elapsed.count() < desiredMs) {
        this_thread::sleep_for(
            chrono::milliseconds(desiredMs - elapsed.count()));
      }
    }
  }

  // ==================================================
  // FINISH
  // ==================================================

  cout << endl;

  cout << "============================================================"
       << endl;

  cout << "Resource monitoring completed." << endl;

  cout << "Alerts generated in this session: " << totalAlertsThisSession
       << endl;

  cout << "Total alerts currently stored: " << resourceAlertHistory.size()
       << endl;

  cout << "============================================================"
       << endl;

  writeLog("RESOURCE_MONITOR", "SUCCESS",
           "Alerts=" + to_string(totalAlertsThisSession));
}

// ======================================================
// V15.2: SHOW RESOURCE ALERT HISTORY
// ======================================================

void showResourceAlertHistory() {
  cout << endl;

  cout << "===================================================================="
          "=========================================="
       << endl;

  cout << "                                         RESOURCE ALERT HISTORY"
       << endl;

  cout << "===================================================================="
          "=========================================="
       << endl;

  if (resourceAlertHistory.empty()) {
    cout << "No resource alerts have been recorded." << endl;

    cout << "Use option 35 to monitor resources first." << endl;

    return;
  }

  cout << left << setw(22) << "TIMESTAMP"

       << setw(10) << "PID"

       << setw(22) << "NAME"

       << setw(12) << "RESOURCE"

       << setw(12) << "VALUE"

       << setw(12) << "THRESHOLD"

       << endl;

  cout << string(90, '-') << endl;

  for (const auto &alert : resourceAlertHistory) {
    cout << left

         << setw(22) << alert.timestamp

         << setw(10) << alert.pid

         << setw(22) << alert.processName.substr(0, 21)

         << setw(12) << alert.resource

         << setw(12) << fixed << setprecision(2) << alert.value

         << setw(12) << alert.threshold

         << endl;
  }

  cout << string(90, '-') << endl;

  cout << "Total Alerts: " << resourceAlertHistory.size() << endl;

  writeLog("SHOW_ALERT_HISTORY", "SUCCESS",
           "Alerts=" + to_string(resourceAlertHistory.size()));
}

// ======================================================
// V15.3: GENERATE SYSTEM SUMMARY REPORT
// ======================================================

#include "project.hpp"
namespace et {

Analysis Detector::update(double x) {
  int n = history.size();
  double mean = n ? accumulate(history.begin(), history.end(), 0.) / n : x;
  double var = 0;
  for (double a : history)
    var += (a - mean) * (a - mean);
  double sd = max(2., sqrt(var / max(n, 1)));
  smooth = n ? .3 * x + .7 * smooth : x;
  double z = n >= 8 ? (x - mean) / sd : 0;
  sum = n >= 8 ? clamp(sum + z - .75, 0., 12.) : 0;
  if (z < 1)
    sum = max(0., sum - 5.);
  double slope = 0;
  if (n > 1) {
    for (int i = 0; i < n; i++)
      slope += (i - (n - 1) * .5) * (history[i] - mean);
    slope /= n * (n * n - 1) / 12.;
  }
  if (z < 3 || n < 8) {
    history.push_back(x);
    if (history.size() > 60)
      history.pop_front();
  }
  return {smooth, z, sum, slope, (smooth >= 90 || sum >= 8 || z >= 4)};
}
} // namespace et
