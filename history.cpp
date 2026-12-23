#include "linux_api.hpp"
string getCurrentTimestamp() {
  time_t now = time(nullptr);

  tm localTime{};

  localtime_r(&now, &localTime);

  ostringstream result;

  result << put_time(&localTime, "%Y-%m-%d %H:%M:%S");

  return result.str();
}
// ======================================================
// V11: WRITE ACTIVITY LOG
// ======================================================

void writeLog(const string &action, const string &status,
              const string &detail) {
  ofstream logFile("taskmanager.log", ios::app);

  if (!logFile.is_open()) {
    return;
  }

  logFile << "[" << getCurrentTimestamp() << "] " << action << " | " << status
          << " | " << detail << endl;
}
// ======================================================
// V11: SHOW ACTIVITY LOG
// ======================================================

void showActivityLog() {
  ifstream logFile("taskmanager.log");

  cout << endl;

  cout << "==============================================" << endl;

  cout << "              ACTIVITY LOG" << endl;

  cout << "==============================================" << endl;

  if (!logFile.is_open()) {
    cout << "No log file exists yet." << endl;

    return;
  }

  string line;

  bool hasLog = false;

  while (getline(logFile, line)) {
    cout << line << endl;

    hasLog = true;
  }

  if (!hasLog) {
    cout << "Activity log is empty." << endl;
  }

  cout << "==============================================" << endl;
}
// ======================================================
// ======================================================
// V12.1: OPEN FILE DESCRIPTOR MONITOR
// ======================================================

vector<PerformanceSample> performanceHistory;

// ======================================================
// V13: SAFE POSITIVE INTEGER INPUT
// ======================================================

bool parsePositiveInteger(const string &text, int &value) {
  if (!isNumber(text)) {
    return false;
  }

  try {
    long long temp = stoll(text);

    if (temp <= 0 || temp > numeric_limits<int>::max()) {
      return false;
    }

    value = static_cast<int>(temp);

    return true;
  } catch (...) {
    return false;
  }
}

// ======================================================
// V13: COLLECT ONE PERFORMANCE SAMPLE
// ======================================================

PerformanceSample collectPerformanceSample() {
  PerformanceSample sample;

  // =========================================
  // 1. TIMESTAMP
  // =========================================

  sample.timestamp = getCurrentTimestamp();

  // =========================================
  // 2. CPU
  // =========================================

  sample.cpuPercent = getCpuUsage();

  // =========================================
  // 3. RAM + SWAP
  // =========================================

  long long memTotal = 0;
  long long memAvailable = 0;
  long long swapTotal = 0;
  long long swapFree = 0;

  getMemoryInfo(memTotal, memAvailable, swapTotal, swapFree);

  long long ramUsed = memTotal - memAvailable;

  long long swapUsed = swapTotal - swapFree;

  sample.ramTotalGB = memTotal / 1024.0 / 1024.0;

  sample.ramUsedGB = ramUsed / 1024.0 / 1024.0;

  if (memTotal > 0) {
    sample.ramPercent = 100.0 * ramUsed / memTotal;
  }

  sample.swapTotalGB = swapTotal / 1024.0 / 1024.0;

  sample.swapUsedGB = swapUsed / 1024.0 / 1024.0;

  if (swapTotal > 0) {
    sample.swapPercent = 100.0 * swapUsed / swapTotal;
  }

  // =========================================
  // 4. LOAD AVERAGE
  // =========================================

  getLoadAverage(sample.load1, sample.load5, sample.load15);

  // =========================================
  // 5. PROCESS COUNT
  // =========================================

  sample.processCount = countProcesses();

  return sample;
}

// ======================================================
// V13.1: RECORD PERFORMANCE HISTORY
// ======================================================

void recordPerformanceHistory() {
  string sampleCountText;
  string intervalText;

  cout << endl;

  cout << "Enter number of samples: ";

  cin >> sampleCountText;

  int sampleCount = 0;

  if (!parsePositiveInteger(sampleCountText, sampleCount)) {
    cout << "Invalid sample count." << endl;

    writeLog("PERFORMANCE_HISTORY", "FAILED",
             "Invalid sample count: " + sampleCountText);

    return;
  }

  cout << "Enter interval in seconds: ";

  cin >> intervalText;

  int intervalSeconds = 0;

  if (!parsePositiveInteger(intervalText, intervalSeconds)) {
    cout << "Invalid interval." << endl;

    writeLog("PERFORMANCE_HISTORY", "FAILED",
             "Invalid interval: " + intervalText);

    return;
  }

  if (sampleCount > 1000) {
    cout << "Maximum number of samples is 1000." << endl;

    return;
  }

  if (intervalSeconds > 3600) {
    cout << "Maximum interval is 3600 seconds." << endl;

    return;
  }

  performanceHistory.clear();

  cout << endl;

  cout << "==============================================" << endl;

  cout << "       PERFORMANCE HISTORY RECORDING" << endl;

  cout << "==============================================" << endl;

  cout << "Samples  : " << sampleCount << endl;

  cout << "Interval : " << intervalSeconds << " second(s)" << endl;

  cout << "==============================================" << endl;

  writeLog("PERFORMANCE_HISTORY", "START",
           "Samples=" + to_string(sampleCount) +
               " Interval=" + to_string(intervalSeconds) + "s");

  // =========================================
  // RECORD LOOP
  // =========================================

  for (int i = 0; i < sampleCount; i++) {
    auto cycleStart = chrono::steady_clock::now();

    PerformanceSample sample = collectPerformanceSample();

    performanceHistory.push_back(sample);

    cout << "[" << i + 1 << "/" << sampleCount << "] " << sample.timestamp
         << " | CPU: " << fixed << setprecision(2) << sample.cpuPercent
         << "% | RAM: " << sample.ramPercent
         << "% | Swap: " << sample.swapPercent << "% | Load1: " << sample.load1
         << " | Processes: " << sample.processCount << endl;

    if (i < sampleCount - 1) {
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

  cout << "==============================================" << endl;

  cout << "Recording completed." << endl;

  cout << "Total samples recorded: " << performanceHistory.size() << endl;

  writeLog("PERFORMANCE_HISTORY", "SUCCESS",
           "Recorded " + to_string(performanceHistory.size()) + " samples");
}

// ======================================================
// V13.2: SHOW PERFORMANCE HISTORY
// ======================================================

void showPerformanceHistory() {
  cout << endl;

  cout << "===================================================================="
          "============================================="
       << endl;

  cout << "                                      PERFORMANCE HISTORY" << endl;

  cout << "===================================================================="
          "============================================="
       << endl;

  if (performanceHistory.empty()) {
    cout << "No performance history available." << endl;

    cout << "Use option 30 to record performance history first." << endl;

    return;
  }

  cout << left << setw(22) << "TIMESTAMP"

       << setw(10) << "CPU%"

       << setw(10) << "RAM%"

       << setw(10) << "SWAP%"

       << setw(10) << "LOAD1"

       << setw(10) << "LOAD5"

       << setw(10) << "LOAD15"

       << setw(12) << "PROCESSES"

       << endl;

  cout << string(94, '-') << endl;

  for (const auto &sample : performanceHistory) {
    cout << left

         << setw(22) << sample.timestamp

         << setw(10) << fixed << setprecision(2) << sample.cpuPercent

         << setw(10) << sample.ramPercent

         << setw(10) << sample.swapPercent

         << setw(10) << sample.load1

         << setw(10) << sample.load5

         << setw(10) << sample.load15

         << setw(12) << sample.processCount

         << endl;
  }

  cout << string(94, '-') << endl;

  cout << "Total Samples: " << performanceHistory.size() << endl;

  writeLog("SHOW_PERFORMANCE_HISTORY", "SUCCESS",
           "Samples=" + to_string(performanceHistory.size()));
}

// ======================================================
// V13.3: EXPORT PERFORMANCE HISTORY TO CSV
// ======================================================

void exportPerformanceHistoryToCSV() {
  if (performanceHistory.empty()) {
    cout << "No performance history to export." << endl;

    cout << "Use option 30 first." << endl;

    return;
  }

  string filename = "performance_history.csv";

  ofstream file(filename);

  if (!file.is_open()) {
    cout << "Failed to create " << filename << "." << endl;

    writeLog("EXPORT_CSV", "FAILED", "Cannot create file");

    return;
  }

  // =========================================
  // CSV HEADER
  // =========================================

  file << "Timestamp,"
       << "CPU_Percent,"
       << "RAM_Percent,"
       << "RAM_Used_GB,"
       << "RAM_Total_GB,"
       << "Swap_Percent,"
       << "Swap_Used_GB,"
       << "Swap_Total_GB,"
       << "Load_1,"
       << "Load_5,"
       << "Load_15,"
       << "Process_Count" << endl;

  // =========================================
  // CSV DATA
  // =========================================

  file << fixed << setprecision(2);

  for (const auto &sample : performanceHistory) {
    file << "\"" << sample.timestamp << "\","

         << sample.cpuPercent << ","

         << sample.ramPercent << ","

         << sample.ramUsedGB << ","

         << sample.ramTotalGB << ","

         << sample.swapPercent << ","

         << sample.swapUsedGB << ","

         << sample.swapTotalGB << ","

         << sample.load1 << ","

         << sample.load5 << ","

         << sample.load15 << ","

         << sample.processCount << endl;
  }

  file.close();

  cout << endl;

  cout << "CSV export completed." << endl;

  cout << "File: " << filename << endl;

  cout << "Samples exported: " << performanceHistory.size() << endl;

  writeLog("EXPORT_CSV", "SUCCESS",
           "File=" + filename +
               " Samples=" + to_string(performanceHistory.size()));
}

// ======================================================
// V13.4: EXPORT PERFORMANCE HISTORY TO JSON
// ======================================================

void exportPerformanceHistoryToJSON() {
  if (performanceHistory.empty()) {
    cout << "No performance history to export." << endl;

    cout << "Use option 30 first." << endl;

    return;
  }

  string filename = "performance_history.json";

  ofstream file(filename);

  if (!file.is_open()) {
    cout << "Failed to create " << filename << "." << endl;

    writeLog("EXPORT_JSON", "FAILED", "Cannot create file");

    return;
  }

  file << fixed << setprecision(2);

  file << "[" << endl;

  for (size_t i = 0; i < performanceHistory.size(); i++) {
    const auto &sample = performanceHistory[i];

    file << "  {" << endl;

    file << "    \"timestamp\": \"" << sample.timestamp << "\"," << endl;

    file << "    \"cpu_percent\": " << sample.cpuPercent << "," << endl;

    file << "    \"ram_percent\": " << sample.ramPercent << "," << endl;

    file << "    \"ram_used_gb\": " << sample.ramUsedGB << "," << endl;

    file << "    \"ram_total_gb\": " << sample.ramTotalGB << "," << endl;

    file << "    \"swap_percent\": " << sample.swapPercent << "," << endl;

    file << "    \"swap_used_gb\": " << sample.swapUsedGB << "," << endl;

    file << "    \"swap_total_gb\": " << sample.swapTotalGB << "," << endl;

    file << "    \"load_1\": " << sample.load1 << "," << endl;

    file << "    \"load_5\": " << sample.load5 << "," << endl;

    file << "    \"load_15\": " << sample.load15 << "," << endl;

    file << "    \"process_count\": " << sample.processCount << endl;

    file << "  }";

    if (i + 1 < performanceHistory.size()) {
      file << ",";
    }

    file << endl;
  }

  file << "]" << endl;

  file.close();

  cout << endl;

  cout << "JSON export completed." << endl;

  cout << "File: " << filename << endl;

  cout << "Samples exported: " << performanceHistory.size() << endl;

  writeLog("EXPORT_JSON", "SUCCESS",
           "File=" + filename +
               " Samples=" + to_string(performanceHistory.size()));
}

// ======================================================
// ======================================================
// V15: RESOURCE ALERTS + SYSTEM SUMMARY REPORT
// ======================================================

// ======================================================
// V15: RESOURCE ALERT INFORMATION
// ======================================================
