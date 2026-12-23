#include "linux_api.hpp"

bool isNumber(const string &str) {
  if (str.empty())
    return false;

  for (char c : str) {
    if (!isdigit(c))
      return false;
  }

  return true;
}

string getValue(const string &line) {
  size_t pos = line.find(':');

  if (pos == string::npos)
    return "";

  string value = line.substr(pos + 1);

  size_t first = value.find_first_not_of(" \t");

  if (first == string::npos)
    return "";

  return value.substr(first);
}
bool readProcessCpuTime(const string &pid, unsigned long long &cpuTime) {
  ifstream file("/proc/" + pid + "/stat");

  if (!file.is_open())
    return false;

  string line;
  getline(file, line);

  size_t rightParen = line.rfind(')');

  if (rightParen == string::npos)
    return false;

  string rest = line.substr(rightParen + 2);

  istringstream iss(rest);

  char state;

  long long ppid;
  long long pgrp;
  long long session;
  long long tty_nr;
  long long tpgid;

  unsigned long long flags;
  unsigned long long minflt;
  unsigned long long cminflt;
  unsigned long long majflt;
  unsigned long long cmajflt;
  unsigned long long utime;
  unsigned long long stime;

  if (!(iss >> state >> ppid >> pgrp >> session >> tty_nr >> tpgid >> flags >>
        minflt >> cminflt >> majflt >> cmajflt >> utime >> stime)) {
    return false;
  }

  cpuTime = utime + stime;

  return true;
}
unordered_map<string, unsigned long long> readAllProcessCpuTimes() {
  unordered_map<string, unsigned long long> result;

  for (const auto &entry : fs::directory_iterator("/proc")) {
    string pid = entry.path().filename().string();

    if (!isNumber(pid))
      continue;

    unsigned long long cpuTime = 0;

    if (readProcessCpuTime(pid, cpuTime))
      result[pid] = cpuTime;
  }

  return result;
}
void printProcessHeader() {
  cout << left << setw(8) << "PID" << setw(23) << "NAME" << right << setw(9)
       << "CPU%" << setw(9) << "MEM%" << "  " << left << setw(15) << "STATE"
       << right << setw(8) << "PPID" << setw(9) << "THREADS" << setw(13)
       << "RAM (KiB)" << '\n';
  cout << string(96, '-') << '\n';
}

void printProcess(const ProcessInfo &p) {
  cout << fixed << setprecision(2) << left << setw(8) << p.pid << setw(23)
       << p.name.substr(0, 22) << right << setw(9) << p.cpuPercent << setw(9)
       << p.memPercent << "  " << left << setw(15) << p.state.substr(0, 14)
       << right << setw(8) << p.ppid << setw(9) << p.threads << setw(13)
       << p.ramKB << '\n';
}

// ======================================================
// V6: PROCESS TREE
// ======================================================

vector<ProcessInfo> collectProcessSnapshot() {
  vector<ProcessInfo> result;

  long long memTotal = 0;
  long long memAvailable = 0;
  long long swapTotal = 0;
  long long swapFree = 0;

  getMemoryInfo(memTotal, memAvailable, swapTotal, swapFree);

  CpuTimes cpuFirst = readCpuTimes();

  auto processCpuFirst = readAllProcessCpuTimes();

  this_thread::sleep_for(chrono::milliseconds(500));

  CpuTimes cpuSecond = readCpuTimes();

  auto processCpuSecond = readAllProcessCpuTimes();

  unsigned long long totalCpuDelta = cpuSecond.total - cpuFirst.total;

  unsigned int cpuCount = thread::hardware_concurrency();

  if (cpuCount == 0) {
    cpuCount = 1;
  }

  for (const auto &entry : fs::directory_iterator("/proc")) {
    string pid = entry.path().filename().string();

    if (!isNumber(pid)) {
      continue;
    }

    string filePath = "/proc/" + pid + "/status";

    ifstream file(filePath);

    if (!file.is_open()) {
      continue;
    }

    string line;

    string name = "";
    string state = "";
    string ppid = "";
    string threads = "";
    string ram = "0 kB";

    while (getline(file, line)) {
      if (line.rfind("Name:", 0) == 0) {
        name = getValue(line);
      }

      else if (line.rfind("State:", 0) == 0) {
        state = getValue(line);
      }

      else if (line.rfind("PPid:", 0) == 0) {
        ppid = getValue(line);
      }

      else if (line.rfind("Threads:", 0) == 0) {
        threads = getValue(line);
      }

      else if (line.rfind("VmRSS:", 0) == 0) {
        ram = getValue(line);
      }
    }

    double processCpuPercent = 0.0;

    auto firstIt = processCpuFirst.find(pid);

    auto secondIt = processCpuSecond.find(pid);

    if (firstIt != processCpuFirst.end() &&
        secondIt != processCpuSecond.end() && totalCpuDelta > 0) {
      if (secondIt->second >= firstIt->second) {
        unsigned long long processDelta = secondIt->second - firstIt->second;

        processCpuPercent = 100.0 * processDelta / totalCpuDelta * cpuCount;
      }
    }

    long long ramKB = 0;

    istringstream ramStream(ram);

    ramStream >> ramKB;

    double memPercent = 0.0;

    if (memTotal > 0) {
      memPercent = 100.0 * ramKB / memTotal;
    }

    ProcessInfo p;

    p.pid = stoi(pid);
    p.name = name;

    p.cpuPercent = processCpuPercent;

    p.memPercent = memPercent;

    p.state = state;

    p.ppid = ppid.empty() ? 0 : stoi(ppid);

    p.threads = threads.empty() ? 0 : stoi(threads);

    p.ramKB = ramKB;

    result.push_back(p);
  }

  sort(result.begin(), result.end(),
       [](const ProcessInfo &a, const ProcessInfo &b) {
         if (a.cpuPercent != b.cpuPercent) {
           return a.cpuPercent > b.cpuPercent;
         }

         return a.pid > b.pid;
       });

  return result;
}
// ======================================================
// V7: REALTIME PROCESS MONITOR
// ======================================================

void realtimeProcessMonitor() {
  int refreshCount;

  cout << "Enter number of refreshes: ";
  cin >> refreshCount;

  if (refreshCount <= 0) {
    cout << "Invalid refresh count." << endl;

    return;
  }

  for (int i = 1; i <= refreshCount; i++) {
    
    vector<ProcessInfo> snapshot = collectProcessSnapshot();

    cout << "\033[2J\033[H" << flush;

    cout << fixed << setprecision(2);

    cout << "========== REALTIME PROCESS MONITOR ==========" << endl;

    cout << "Refresh       : " << i << " / " << refreshCount << endl;

    cout << "Total Process : " << snapshot.size() << endl;

    cout << "Sort          : CPU% High to Low" << endl;

    cout << endl;

    printProcessHeader();

    for (const auto &p : snapshot) {
      printProcess(p);
    }

    if (i < refreshCount) {
      this_thread::sleep_for(chrono::milliseconds(500));
    }
  }

  cout << "\nRealtime process monitoring finished." << endl;
}
// ======================================================
// V9: READ FIELD FROM /proc/PID/status
// ======================================================

string readProcessStatusField(int pid, const string &fieldName) {
  string path = "/proc/" + to_string(pid) + "/status";

  ifstream file(path);

  if (!file.is_open()) {
    return "Unavailable";
  }

  string line;

  while (getline(file, line)) {
    string prefix = fieldName + ":";

    if (line.rfind(prefix, 0) == 0) {
      string value = line.substr(prefix.size());

      // Remove whitespace at beginning
      size_t first = value.find_first_not_of(" \t");

      if (first == string::npos) {
        return "";
      }

      return value.substr(first);
    }
  }

  return "Unavailable";
}
// ======================================================
// V9: READ PROCESS COMMAND LINE
// ======================================================

string readProcessCommandLine(int pid) {
  string path = "/proc/" + to_string(pid) + "/cmdline";

  ifstream file(path, ios::binary);

  if (!file.is_open()) {
    return "Unavailable";
  }

  string command((istreambuf_iterator<char>(file)),
                 istreambuf_iterator<char>());

  // /proc/PID/cmdline separates arguments with '\0'
  replace(command.begin(), command.end(), '\0', ' ');

  // Remove trailing spaces
  while (!command.empty() && command.back() == ' ') {
    command.pop_back();
  }

  if (command.empty()) {
    return "(empty or kernel process)";
  }

  return command;
}
// ======================================================
// V9: READ /proc SYMBOLIC LINK
// ======================================================

string readProcessLink(const string &path) {
  error_code ec;

  fs::path result = fs::read_symlink(path, ec);

  if (ec) {
    return "Unavailable";
  }

  return result.string();
}
// ======================================================
// V9: PRINT PROCESS DETAILS
// ======================================================

void printProcessDetails(int pid) {
  // =========================================
  // 1. GET FRESH PROCESS SNAPSHOT
  // =========================================

  vector<ProcessInfo> snapshot = collectProcessSnapshot();

  const ProcessInfo *target = nullptr;

  for (const auto &p : snapshot) {
    if (p.pid == pid) {
      target = &p;
      break;
    }
  }

  // =========================================
  // 2. PROCESS NOT FOUND
  // =========================================

  if (target == nullptr) {
    cout << "PID " << pid << " not found." << endl;

    return;
  }

  const ProcessInfo &p = *target;

  // =========================================
  // 3. READ ADDITIONAL /proc INFORMATION
  // =========================================

  string procPath = "/proc/" + to_string(pid);

  string executable = readProcessLink(procPath + "/exe");

  string workingDirectory = readProcessLink(procPath + "/cwd");

  string commandLine = readProcessCommandLine(pid);

  string virtualMemory = readProcessStatusField(pid, "VmSize");

  string uid = readProcessStatusField(pid, "Uid");

  // =========================================
  // 4. PRINT DETAILS
  // =========================================

  cout << endl;

  cout << "============================================================"
       << endl;

  cout << "                    PROCESS DETAILS" << endl;

  cout << "============================================================"
       << endl;

  cout << "PID              : " << p.pid << endl;

  cout << "Name             : " << p.name << endl;

  cout << "State            : " << p.state << endl;

  cout << "Parent PID       : " << p.ppid << endl;

  cout << "Threads          : " << p.threads << endl;

  cout << fixed << setprecision(2);

  cout << "CPU Usage        : " << p.cpuPercent << " %" << endl;

  cout << "Memory Usage     : " << p.memPercent << " %" << endl;

  cout << "Resident Memory  : " << p.ramKB << " kB" << endl;

  cout << "Virtual Memory   : " << virtualMemory << endl;

  cout << "UID              : " << uid << endl;

  cout << "Executable       : " << executable << endl;

  cout << "Working Dir      : " << workingDirectory << endl;

  cout << "Command Line     : " << commandLine << endl;

  cout << "============================================================"
       << endl;
}
// ======================================================
// V9: SHOW PROCESS DETAILS BY PID
// ======================================================

void showProcessDetailsByPid() {
  string pidText;

  cout << endl;

  cout << "Enter PID: ";

  cin >> pidText;

  // =========================================
  // CHECK INPUT
  // =========================================

  if (!isNumber(pidText)) {
    cout << "Invalid PID. PID must contain only digits." << endl;

    return;
  }

  // Do not use stoi() here.
  // Compare PID as text to avoid out_of_range
  // when input is extremely large.

  vector<ProcessInfo> snapshot = collectProcessSnapshot();

  int foundPid = -1;

  for (const auto &p : snapshot) {
    if (to_string(p.pid) == pidText) {
      foundPid = p.pid;
      break;
    }
  }

  if (foundPid == -1) {
    cout << "PID " << pidText << " not found." << endl;

    return;
  }

  printProcessDetails(foundPid);
}
// ======================================================
// V10: GET PROCESS NICE VALUE
// ======================================================

using U64 = unsigned long long;
static string procFile(int pid, const string &file) {
  return "/proc/" + to_string(pid) + "/" + file;
}
static string trimCopy(const string &s) {
  size_t b = s.find_first_not_of(" \t\r\n");
  if (b == string::npos)
    return "";
  size_t e = s.find_last_not_of(" \t\r\n");
  return s.substr(b, e - b + 1);
}
static string readField(int pid, const string &key) {
  ifstream f(procFile(pid, "status"));
  string s;
  while (getline(f, s))
    if (s.rfind(key + ":", 0) == 0)
      return trimCopy(s.substr(key.size() + 1));
  return "N/A";
}
static bool parsePid(const string &input, int &pid) {
  if (!isNumber(input))
    return false;
  try {
    auto n = stoll(input);
    if (n <= 0 || n > INT_MAX)
      return false;
    pid = (int)n;
    return true;
  } catch (...) {
    return false;
  }
}
static int askPid() {
  string x;
  cout << "Enter PID: ";
  cin >> x;
  int n;
  if (!parsePid(x, n)) {
    cout << "Invalid PID.\n";
    return -1;
  }
  return n;
}
static int askBounded(const string &question, int lo, int hi) {
  cout << question;
  string x;
  cin >> x;
  int n;
  if (!parsePositiveInteger(x, n) || n < lo || n > hi) {
    cout << "Invalid value (" << lo << ".." << hi << ").\n";
    return -1;
  }
  return n;
}
static bool processExists(int pid) {
  error_code ec;
  return fs::exists("/proc/" + to_string(pid), ec);
}
struct RichStat {
  int pid = 0, ppid = 0, priority = 0, nice = 0;
  char state = '?';
  U64 utime = 0, stime = 0, starttime = 0, minflt = 0, majflt = 0;
  bool valid = false;
};
static RichStat richStat(int pid) {
  RichStat r;
  ifstream f(procFile(pid, "stat"));
  string ln;
  if (!getline(f, ln))
    return r;
  auto a = ln.find('('), b = ln.rfind(')');
  if (a == string::npos || b == string::npos || b <= a)
    return r;
  string rest = ln.substr(b + 1);
  istringstream ss(rest);
  vector<string> fields;
  string token;
  while (ss >> token)
    fields.push_back(token);
  // fields[0] == state (field 3 of /proc/[pid]/stat)
  if (fields.size() < 20)
    return r;
  try {
    r.pid = pid;
    r.state = fields[0][0];
    r.ppid = stoi(fields[1]);
    r.minflt = stoull(fields[7]);
    r.majflt = stoull(fields[9]);
    r.utime = stoull(fields[11]);
    r.stime = stoull(fields[12]);
    r.priority = stoi(fields[15]);
    r.nice = stoi(fields[16]);
    r.starttime = stoull(fields[19]);
    r.valid = true;
  } catch (...) {
    r.valid = false;
  }
  return r;
}
static U64 cpuNumberTotal(const vector<U64> &v) {
  U64 s = 0;
  for (auto x : v)
    s += x;
  return s;
}
static vector<U64> readCpuNumbers(const string &label) {
  ifstream f("/proc/stat");
  string line;
  while (getline(f, line)) {
    istringstream ss(line);
    string name;
    ss >> name;
    if (name != label)
      continue;
    vector<U64> a;
    U64 n;
    while (ss >> n)
      a.push_back(n);
    return a;
  }
  return {};
}
static map<string, vector<U64>> readPerCore() {
  map<string, vector<U64>> m;
  ifstream f("/proc/stat");
  string ln;
  while (getline(f, ln)) {
    istringstream ss(ln);
    string name;
    ss >> name;
    if (name.size() <= 3 || name.rfind("cpu", 0) != 0 ||
        !isNumber(name.substr(3)))
      continue;
    U64 v;
    vector<U64> values;
    while (ss >> v)
      values.push_back(v);
    m[name] = move(values);
  }
  return m;
}
static double cpuPercentDelta(const vector<U64> &a, const vector<U64> &b) {
  if (a.size() < 4 || b.size() < 4)
    return 0;
  U64 ta = cpuNumberTotal(a), tb = cpuNumberTotal(b);
  if (tb <= ta)
    return 0;
  U64 ia = a[3] + (a.size() > 4 ? a[4] : 0),
      ib = b[3] + (b.size() > 4 ? b[4] : 0);
  return 100.0 * (1.0 - double(ib >= ia ? ib - ia : 0) / double(tb - ta));
}

void monitorPerCoreCpu() {
  // ===== 1. SAVE TERMINAL SETTINGS =====

  struct TerminalGuard {
    termios oldSettings{};
    bool rawEnabled = false;

    TerminalGuard() {
      if (isatty(STDIN_FILENO) && tcgetattr(STDIN_FILENO, &oldSettings) == 0) {
        termios newSettings = oldSettings;

        newSettings.c_lflag &= ~(ICANON | ECHO);
        newSettings.c_cc[VMIN] = 0;
        newSettings.c_cc[VTIME] = 0;

        rawEnabled = tcsetattr(STDIN_FILENO, TCSANOW, &newSettings) == 0;

        if (rawEnabled) {
          tcflush(STDIN_FILENO, TCIFLUSH);
        }
      }

      // Use a separate terminal screen.
      cout << "\033[?1049h";
      cout << "\033[?25l";
      cout << flush;
    }

    ~TerminalGuard() {
      // Restore cursor and main terminal screen.
      cout << "\033[?25h";
      cout << "\033[?1049l";
      cout << flush;

      if (rawEnabled) {
        tcsetattr(STDIN_FILENO, TCSANOW, &oldSettings);
      }
    }
  };

  // ===== 2. READ FIRST CPU SAMPLE =====

  auto previousCores = readPerCore();
  auto previousTotal = readCpuNumbers("cpu");

  if (previousCores.empty() || previousTotal.empty()) {
    cout << "Cannot read CPU information.\n";
    return;
  }

  TerminalGuard terminal;

  int updateCount = 0;
  bool running = true;

  // ===== 3. REALTIME LOOP =====

  while (running) {
    // Wait exactly one sampling interval.
    auto deadline = chrono::steady_clock::now() + chrono::seconds(1);

    while (chrono::steady_clock::now() < deadline) {
      auto remaining = chrono::duration_cast<chrono::microseconds>(
          deadline - chrono::steady_clock::now());

      if (remaining.count() <= 0) {
        break;
      }

      fd_set readSet;

      FD_ZERO(&readSet);
      FD_SET(STDIN_FILENO, &readSet);

      timeval timeout{};

      timeout.tv_sec = static_cast<long>(remaining.count() / 1000000);

      timeout.tv_usec = static_cast<long>(remaining.count() % 1000000);

      int result =
          select(STDIN_FILENO + 1, &readSet, nullptr, nullptr, &timeout);

      if (result > 0 && FD_ISSET(STDIN_FILENO, &readSet)) {
        char key = '\0';

        if (read(STDIN_FILENO, &key, 1) == 1) {
          if (key == 'q' || key == 'Q') {
            running = false;
            break;
          }
        }
      } else if (result < 0 && errno != EINTR) {
        running = false;
        break;
      }
    }

    if (!running) {
      break;
    }

    // ===== 4. READ CURRENT CPU SAMPLE =====

    auto currentCores = readPerCore();
    auto currentTotal = readCpuNumbers("cpu");

    if (currentCores.empty() || currentTotal.empty()) {
      cout << "Cannot update CPU information.\n";
      break;
    }

    double overall = cpuPercentDelta(previousTotal, currentTotal);

    overall = clamp(overall, 0.0, 100.0);

    updateCount++;

    // ===== 5. UPDATE SAME SCREEN =====

    // Move cursor to top-left.
    // Erase the old content.
    cout << "\033[H\033[2J";

    cout << "====================================================\n";
    cout << "             REALTIME CPU CORE MONITOR\n";
    cout << "====================================================\n";

    cout << "Refresh interval : 1 second\n";
    cout << "Update number    : " << updateCount << "\n";
    cout << "Logical CPUs     : " << currentCores.size() << "\n\n";

    cout << fixed << setprecision(2);

    cout << "Overall CPU Usage: " << overall << "%\n\n";

    cout << left << setw(9) << "CPU" << setw(25) << "USAGE BAR"
         << "CPU%\n";

    cout << string(47, '-') << "\n";

    // ===== 6. SORT CPU BY NUMERIC INDEX =====

    vector<pair<string, vector<U64>>> sortedCores(currentCores.begin(),
                                                  currentCores.end());

    sort(sortedCores.begin(), sortedCores.end(),
         [](const auto &a, const auto &b) {
           return stoi(a.first.substr(3)) < stoi(b.first.substr(3));
         });

    // ===== 7. DISPLAY CPU BARS =====

    for (const auto &[name, times] : sortedCores) {
      auto it = previousCores.find(name);

      if (it == previousCores.end()) {
        continue;
      }

      double percent = cpuPercentDelta(it->second, times);

      percent = clamp(percent, 0.0, 100.0);

      const int barWidth = 20;

      int filled = static_cast<int>(round(percent * barWidth / 100.0));

      string bar =
          "[" + string(filled, '#') + string(barWidth - filled, '-') + "]";

      cout << left << setw(9) << name << setw(25) << bar << right << setw(6)
           << percent << "%\n";
    }

    cout << "\n====================================================\n";
    cout << "CPU values update automatically every second.\n";
    cout << "Press Q to return to the main menu.\n";
    cout << "====================================================\n";

    cout << flush;

    // ===== 8. SAVE CURRENT SAMPLE =====

    previousCores = move(currentCores);
    previousTotal = move(currentTotal);
  }

  // TerminalGuard automatically restores
  // the original screen and keyboard settings.
}

// Process identity = (PID,starttime); PID alone may be reused.
using ProcessIdentity = pair<int, U64>;
static map<ProcessIdentity, string> captureIdentities() {
  map<ProcessIdentity, string> found;
  error_code ec;
  fs::directory_iterator it("/proc",
                            fs::directory_options::skip_permission_denied, ec),
      end;
  for (; !ec && it != end; it.increment(ec)) {
    string n = it->path().filename().string();
    int pid;
    if (!parsePid(n, pid))
      continue;
    auto r = richStat(pid);
    if (!r.valid)
      continue;
    string name = readField(pid, "Name");
    found[{pid, r.starttime}] = name;
  }
  return found;
}

void watchProcessLifecycle() {
  // MENU 39: H = History, B = Back, N/P = Pages, Q = Quit.

  // ===== 1. TERMINAL CONFIGURATION =====

  struct TerminalSession {
    termios original{};
    bool ready = false;

    TerminalSession() {
      if (isatty(STDIN_FILENO) && tcgetattr(STDIN_FILENO, &original) == 0) {
        termios settings = original;

        settings.c_lflag &= ~(ICANON | ECHO);
        settings.c_cc[VMIN] = 0;
        settings.c_cc[VTIME] = 0;

        ready = tcsetattr(STDIN_FILENO, TCSANOW, &settings) == 0;

        if (ready) {
          tcflush(STDIN_FILENO, TCIFLUSH);

          // Open a separate terminal screen.
          cout << "\033[?1049h\033[?25l" << flush;
        }
      }
    }

    ~TerminalSession() {
      if (ready) {
        // Restore original terminal.
        cout << "\033[?25h\033[?1049l" << flush;

        tcsetattr(STDIN_FILENO, TCSANOW, &original);
      }
    }
  };

  // ===== 2. HISTORY CONFIGURATION =====

  const string historyFile = "process_lifecycle_history.log";

  const size_t liveEventLimit = 10;
  const size_t maxMemoryEvents = 20000;

  auto previous = captureIdentities();

  vector<string> history;
  vector<string> recentEvents;

  // ===== 3. LOAD PREVIOUS HISTORY =====

  {
    ifstream input(historyFile);
    string line;

    while (getline(input, line)) {
      if (!line.empty()) {
        history.push_back(line);

        if (history.size() > maxMemoryEvents) {
          history.erase(history.begin());
        }
      }
    }
  }

  TerminalSession terminal;

  if (!terminal.ready) {
    cout << "Menu 39 requires an interactive Linux terminal.\n";
    return;
  }

  // ===== 4. MONITORING STATE =====

  bool running = true;
  bool historyMode = false;

  size_t historyPage = 0;

  unsigned long long scanCount = 0;
  unsigned long long newCount = 0;
  unsigned long long exitCount = 0;

  auto nextScan = chrono::steady_clock::now() + chrono::seconds(1);

  // ===== 5. SAVE ONE PROCESS EVENT =====

  auto saveEvent = [&](const string &action, int pid, const string &name) {
    // Timestamp: YYYY-MM-DD HH:MM:SS
    string event = "[" + getCurrentTimestamp() + "] [" + action +
                   "] PID=" + to_string(pid) + " Name=" + name;

    // Store in memory.
    history.push_back(event);

    if (history.size() > maxMemoryEvents) {
      history.erase(history.begin());
    }

    // Recent events for live dashboard.
    recentEvents.push_back(event);

    if (recentEvents.size() > liveEventLimit) {
      recentEvents.erase(recentEvents.begin());
    }

    // Save permanently to file.
    ofstream output(historyFile, ios::app);

    if (output) {
      output << event << '\n';
    }
  };

  // ===== 6. DISPLAY ONE FIXED SCREEN =====

  // ===== DISPLAY ONE FIXED REALTIME SCREEN =====

  auto render = [&]() {
    // Get current terminal dimensions.
    winsize windowSize{};

    int terminalRows = 24;
    int terminalCols = 80;

    if (ioctl(STDOUT_FILENO, TIOCGWINSZ, &windowSize) == 0) {
      if (windowSize.ws_row > 0) {
        terminalRows = windowSize.ws_row;
      }

      if (windowSize.ws_col > 0) {
        terminalCols = windowSize.ws_col;
      }
    }

    // Reserve space for title, statistics and controls.
    int maxEvents = max(1, terminalRows - 11);

    // Prepare output in memory before displaying.
    vector<string> lines;

    lines.push_back("==================================================");

    if (historyMode) {
      lines.push_back("          PROCESS EVENT HISTORY");
    } else {
      lines.push_back("       REALTIME PROCESS MONITOR");
    }

    lines.push_back("==================================================");

    lines.push_back("Time: " + getCurrentTimestamp() + " | Refresh: 1 second");

    lines.push_back("Scans: " + to_string(scanCount) +
                    " | Processes: " + to_string(previous.size()));

    lines.push_back("NEW: " + to_string(newCount) +
                    " | EXIT: " + to_string(exitCount));

    lines.push_back("--------------------------------------------------");

    // ===== REALTIME VIEW =====

    if (!historyMode) {
      lines.push_back("RECENT PROCESS EVENTS:");

      int available = min(maxEvents, static_cast<int>(recentEvents.size()));

      if (available == 0) {
        lines.push_back("No changes detected.");
      } else {
        int first = static_cast<int>(recentEvents.size()) - available;

        for (int i = first; i < static_cast<int>(recentEvents.size()); ++i) {
          lines.push_back(recentEvents[i]);
        }
      }

      lines.push_back("--------------------------------------------------");

      lines.push_back("H: History  |  Q: Main menu");
    }

    // ===== HISTORY VIEW =====

    else {
      size_t pageSize = static_cast<size_t>(maxEvents);

      size_t pages = max<size_t>(1, (history.size() + pageSize - 1) / pageSize);

      if (historyPage >= pages) {
        historyPage = pages - 1;
      }

      lines.push_back("HISTORY PAGE " + to_string(historyPage + 1) + "/" +
                      to_string(pages));

      size_t skip = historyPage * pageSize;

      size_t count = min(pageSize, history.size() - skip);

      if (history.empty()) {
        lines.push_back("No saved events.");
      }

      for (size_t i = 0; i < count; ++i) {
        lines.push_back(history[history.size() - 1 - skip - i]);
      }

      lines.push_back("--------------------------------------------------");

      lines.push_back("B: Live | N: Older | P: Newer | Q: Quit");
    }

    // ===== RENDER WITHOUT SCROLLING =====

    // Move cursor to top-left and clear screen.
    cout << "\033[H\033[2J";

    int visibleLines = min(static_cast<int>(lines.size()), terminalRows);

    for (int i = 0; i < visibleLines; ++i) {
      string text = lines[i];

      // Prevent long lines from wrapping.
      int maxWidth = max(1, terminalCols - 1);

      if (static_cast<int>(text.size()) > maxWidth) {
        text.resize(maxWidth);
      }

      cout << text;

      // Do not output newline after the final line.
      if (i + 1 < visibleLines) {
        cout << '\n';
      }
    }

    cout << flush;
  };

  // ===== 7. INITIAL DISPLAY =====

  render();

  // ===== 8. REALTIME MONITOR LOOP =====

  while (running) {
    const auto now = chrono::steady_clock::now();

    // ===== 8A. SCAN EVERY SECOND =====

    if (now >= nextScan) {
      const auto current = captureIdentities();

      // Find new processes.
      for (const auto &[identity, name] : current) {
        if (!previous.count(identity)) {
          saveEvent("NEW", identity.first, name);
          ++newCount;
        }
      }

      // Find exited processes.
      for (const auto &[identity, name] : previous) {
        if (!current.count(identity)) {
          saveEvent("EXIT", identity.first, name);
          ++exitCount;
        }
      }

      previous = current;

      ++scanCount;

      nextScan = chrono::steady_clock::now() + chrono::seconds(1);

      // Update the same dashboard.
      render();

      continue;
    }

    // ===== 8B. WAIT FOR KEYBOARD INPUT =====

    const auto remaining =
        chrono::duration_cast<chrono::microseconds>(nextScan - now);

    timeval timeout{};

    timeout.tv_sec = static_cast<long>(remaining.count() / 1000000);

    timeout.tv_usec = static_cast<long>(remaining.count() % 1000000);

    fd_set inputs;

    FD_ZERO(&inputs);
    FD_SET(STDIN_FILENO, &inputs);

    const int ready =
        select(STDIN_FILENO + 1, &inputs, nullptr, nullptr, &timeout);

    if (ready < 0) {
      if (errno == EINTR) {
        continue;
      }

      break;
    }

    if (ready == 0) {
      continue;
    }

    char key = '\0';

    if (read(STDIN_FILENO, &key, 1) != 1) {
      continue;
    }

    key = static_cast<char>(tolower(static_cast<unsigned char>(key)));

    bool changed = false;

    // ===== 9. KEYBOARD COMMANDS =====

    if (key == 'q') {
      // Quit menu 39.
      running = false;
    } else if (key == 'h') {
      // Open event history.
      historyMode = true;
      historyPage = 0;
      changed = true;
    } else if (key == 'b') {
      // Return to realtime monitor.
      historyMode = false;
      changed = true;
    } else if (key == 'n' && historyMode) {
      // Older history page.
      winsize ws{};
      ioctl(STDOUT_FILENO, TIOCGWINSZ, &ws);

      size_t pageSize =
          static_cast<size_t>(max(1, static_cast<int>(ws.ws_row) - 11));

      const size_t pages =
          max<size_t>(1, (history.size() + pageSize - 1) / pageSize);

      if (historyPage + 1 < pages) {
        ++historyPage;
      }

      changed = true;
    } else if (key == 'p' && historyMode) {
      // Newer history page.
      if (historyPage > 0) {
        --historyPage;
      }

      changed = true;
    }

    if (changed) {
      render();
    }
  }

  // TerminalSession automatically restores
  // the original screen and keyboard.
}

#include <sys/ioctl.h>

// =============================================================
// SHARED REALTIME TERMINAL HELPERS FOR MENU 40-47
// =============================================================

struct RealtimeTerminal {
  termios oldSettings{};
  bool active = false;

  RealtimeTerminal() {
    if (!isatty(STDIN_FILENO) || tcgetattr(STDIN_FILENO, &oldSettings) != 0) {
      return;
    }

    termios settings = oldSettings;
    settings.c_lflag &= ~(ICANON | ECHO);
    settings.c_cc[VMIN] = 0;
    settings.c_cc[VTIME] = 0;

    if (tcsetattr(STDIN_FILENO, TCSANOW, &settings) != 0) {
      return;
    }

    active = true;
    tcflush(STDIN_FILENO, TCIFLUSH);

    cout << "\033[?1049h\033[?25l" << flush;
  }

  ~RealtimeTerminal() {
    if (!active) {
      return;
    }

    cout << "\033[?25h\033[?1049l" << flush;

    tcsetattr(STDIN_FILENO, TCSANOW, &oldSettings);
  }
};

// Display one fixed screen without terminal scrolling.

static void drawRealtimeFrame(const vector<string> &lines) {
  winsize ws{};

  int rows = 24;
  int cols = 80;

  if (ioctl(STDOUT_FILENO, TIOCGWINSZ, &ws) == 0) {
    if (ws.ws_row > 0) {
      rows = ws.ws_row;
    }

    if (ws.ws_col > 0) {
      cols = ws.ws_col;
    }
  }

  cout << "\033[H\033[2J";

  int visibleLines = min(static_cast<int>(lines.size()), max(1, rows - 1));

  int maxWidth = max(1, cols - 1);

  for (int i = 0; i < visibleLines; i++) {
    cout << lines[i].substr(0, static_cast<size_t>(maxWidth));

    if (i + 1 < visibleLines) {
      cout << '\n';
    }
  }

  cout << flush;
}

// Wait one second or return when Q is pressed.

static bool waitForQuitKey() {
  auto deadline = chrono::steady_clock::now() + chrono::seconds(1);

  while (true) {
    auto remaining = chrono::duration_cast<chrono::microseconds>(
        deadline - chrono::steady_clock::now());

    if (remaining.count() <= 0) {
      return false;
    }

    fd_set readSet;

    FD_ZERO(&readSet);
    FD_SET(STDIN_FILENO, &readSet);

    timeval timeout{};

    timeout.tv_sec = static_cast<long>(remaining.count() / 1000000);

    timeout.tv_usec = static_cast<long>(remaining.count() % 1000000);

    int result = select(STDIN_FILENO + 1, &readSet, nullptr, nullptr, &timeout);

    if (result == 0) {
      return false;
    }

    if (result < 0) {
      if (errno == EINTR) {
        continue;
      }

      return true;
    }

    char key = '\0';

    if (read(STDIN_FILENO, &key, 1) == 1) {
      if (key == 'q' || key == 'Q') {
        return true;
      }
    }
  }
}

static string percentageText(double value) {
  ostringstream output;

  output << fixed << setprecision(2) << value << "%";

  return output.str();
}

// =============================================================
// MENU 40 - REALTIME PROCESS STATE STATISTICS
// =============================================================

void showStateStatistics() {
  // Keep the previously defined input helper.
  (void)askBounded;

  RealtimeTerminal terminal;

  if (!terminal.active) {
    cout << "Interactive terminal required.\n";
    return;
  }

  // Fixed order: R, S, D, T, Z, I.

  const vector<pair<char, string>> states = {
      {'R', "Running"}, {'S', "Sleeping"}, {'D', "Uninterruptible"},
      {'T', "Stopped"}, {'Z', "Zombie"},   {'I', "Idle"}};

  unsigned long long scanCount = 0;

  while (true) {
    // ===== 1. COLLECT PROCESS STATES =====

    map<char, int> counts;

    for (const auto &state : states) {
      counts[state.first] = 0;
    }

    int totalProcesses = 0;
    int otherStates = 0;

    auto snapshot = captureIdentities();

    for (const auto &[identity, name] : snapshot) {
      (void)name;

      RichStat info = richStat(identity.first);

      if (!info.valid || info.starttime != identity.second) {
        continue;
      }

      totalProcesses++;

      if (counts.count(info.state) > 0) {
        counts[info.state]++;
      } else {
        otherStates++;
      }
    }

    // ===== 2. BUILD FIXED DISPLAY =====

    vector<string> lines = {
        "=========================================================",
        "              REALTIME PROCESS STATE MONITOR",
        "=========================================================",
        "Time: " + getCurrentTimestamp() + " | Interval: 1 second",
        "Scan: " + to_string(++scanCount) +
            " | Total processes: " + to_string(totalProcesses),
        "---------------------------------------------------------",
        "STATE  DESCRIPTION           COUNT    PERCENT",
        "---------------------------------------------------------"};

    // ===== 3. SHOW STATES IN FIXED ORDER =====

    for (const auto &[state, description] : states) {
      int count = counts[state];

      double percent = 0.0;

      if (totalProcesses > 0) {
        percent = 100.0 * count / totalProcesses;
      }

      ostringstream row;

      row << left << setw(7) << state << setw(22) << description << right
          << setw(7) << count << setw(11) << percentageText(percent);

      lines.push_back(row.str());
    }

    // ===== 4. OTHER STATES =====

    double otherPercent = 0.0;

    if (totalProcesses > 0) {
      otherPercent = 100.0 * otherStates / totalProcesses;
    }

    ostringstream otherRow;

    otherRow << left << setw(7) << "Other" << setw(22) << "Other states"
             << right << setw(7) << otherStates << setw(11)
             << percentageText(otherPercent);

    lines.push_back(otherRow.str());

    lines.push_back(
        "---------------------------------------------------------");

    lines.push_back("Q: Return to main menu");

    // ===== 5. REFRESH SAME SCREEN =====

    drawRealtimeFrame(lines);

    if (waitForQuitKey()) {
      break;
    }
  }
}

// =============================================================
// MENU 41 - REALTIME PROCESS I/O MONITOR
// =============================================================

struct IoCounters {
  U64 rchar = 0;
  U64 wchar = 0;
  U64 readBytes = 0;
  U64 writeBytes = 0;

  bool valid = false;
};

static IoCounters readIo(int pid) {
  IoCounters counters;

  ifstream file(procFile(pid, "io"));

  if (!file) {
    return counters;
  }

  string key;
  U64 value = 0;

  while (file >> key >> value) {
    if (key == "rchar:") {
      counters.rchar = value;
    } else if (key == "wchar:") {
      counters.wchar = value;
    } else if (key == "read_bytes:") {
      counters.readBytes = value;
    } else if (key == "write_bytes:") {
      counters.writeBytes = value;
    }
  }

  counters.valid = !file.bad();

  return counters;
}

void monitorProcessIo() {
  // ===== 1. SELECT PROCESS =====

  int pid = askPid();

  if (pid < 0) {
    return;
  }

  RichStat identity = richStat(pid);

  IoCounters before = readIo(pid);

  if (!identity.valid || !before.valid) {
    cout << "Cannot read process I/O information.\n";
    cout << "Process may have exited or access is denied.\n";

    return;
  }

  // ===== 2. ENABLE REALTIME SCREEN =====

  RealtimeTerminal terminal;

  if (!terminal.active) {
    cout << "Interactive terminal required.\n";
    return;
  }

  auto lastTime = chrono::steady_clock::now();

  unsigned long long scanCount = 0;

  // ===== 3. REALTIME LOOP =====

  while (true) {
    if (waitForQuitKey()) {
      break;
    }

    IoCounters after = readIo(pid);

    RichStat current = richStat(pid);

    if (!after.valid || !current.valid ||
        current.starttime != identity.starttime) {
      drawRealtimeFrame({"PROCESS I/O MONITOR",
                         "Process exited, PID was reused, or access denied.",
                         "Press Q to return to menu."});

      while (!waitForQuitKey()) {
      }

      break;
    }

    // ===== 4. CALCULATE TRANSFER RATE =====

    auto now = chrono::steady_clock::now();

    double seconds = chrono::duration<double>(now - lastTime).count();

    auto calculateRate = [seconds](U64 oldValue, U64 newValue) -> double {
      if (seconds <= 0 || newValue < oldValue) {
        return 0.0;
      }

      return (newValue - oldValue) / seconds / 1024.0;
    };

    auto formatRate = [](double value) -> string {
      ostringstream output;

      output << fixed << setprecision(2) << value << " KiB/s";

      return output.str();
    };

    double diskRead = calculateRate(before.readBytes, after.readBytes);

    double diskWrite = calculateRate(before.writeBytes, after.writeBytes);

    double readChar = calculateRate(before.rchar, after.rchar);

    double writeChar = calculateRate(before.wchar, after.wchar);

    // ===== 5. DISPLAY =====

    vector<string> lines = {
        "=======================================================",
        "                REALTIME PROCESS I/O",
        "=======================================================",
        "Time: " + getCurrentTimestamp() + " | Refresh: 1 second",
        "PID: " + to_string(pid) + " | Sample: " + to_string(++scanCount),
        "-------------------------------------------------------",
        "Disk read  : " + formatRate(diskRead),
        "Disk write : " + formatRate(diskWrite),
        "rchar      : " + formatRate(readChar),
        "wchar      : " + formatRate(writeChar),
        "-------------------------------------------------------",
        "rchar/wchar are not necessarily physical disk I/O.",
        "Q: Return to main menu"};

    drawRealtimeFrame(lines);

    // ===== 6. SAVE SAMPLE =====

    before = after;
    lastTime = now;
  }
}

// =============================================================
// MENU 42 - REALTIME CPU USER / SYSTEM ANALYSIS
// =============================================================

void monitorCpuUserSystem() {
  // ===== 1. READ FIRST CPU SAMPLE =====

  vector<U64> before = readCpuNumbers("cpu");

  if (before.size() < 8) {
    cout << "Cannot read /proc/stat CPU counters.\n";
    return;
  }

  RealtimeTerminal terminal;

  if (!terminal.active) {
    cout << "Interactive terminal required.\n";
    return;
  }

  unsigned long long scanCount = 0;

  // ===== 2. REALTIME LOOP =====

  while (true) {
    if (waitForQuitKey()) {
      break;
    }

    vector<U64> after = readCpuNumbers("cpu");

    if (after.size() < 8) {
      drawRealtimeFrame(
          {"Cannot read CPU counters.", "Q: Return to main menu"});

      while (!waitForQuitKey()) {
      }

      break;
    }

    // ===== 3. CALCULATE CPU TIME DIFFERENCE =====

    U64 oldTotal = cpuNumberTotal(before);
    U64 newTotal = cpuNumberTotal(after);

    double total = 0.0;

    if (newTotal > oldTotal) {
      total = static_cast<double>(newTotal - oldTotal);
    }

    auto diff = [&](size_t index) -> double {
      if (after[index] < before[index]) {
        return 0.0;
      }

      return static_cast<double>(after[index] - before[index]);
    };

    double userTime = diff(0) + diff(1);

    double systemTime = diff(2) + diff(5) + diff(6);

    double otherTime = max(0.0, total - userTime - systemTime);

    auto percent = [total](double value) -> string {
      if (total <= 0) {
        return percentageText(0.0);
      }

      return percentageText(100.0 * value / total);
    };

    // ===== 4. DISPLAY =====

    vector<string> lines = {
        "=======================================================",
        "                 REALTIME CPU MODES",
        "=======================================================",
        "Time: " + getCurrentTimestamp() + " | Refresh: 1 second",
        "Sample: " + to_string(++scanCount),
        "-------------------------------------------------------",
        "User + Nice             : " + percent(userTime),
        "System + IRQ + SoftIRQ  : " + percent(systemTime),
        "Other CPU states        : " + percent(otherTime),
        "-------------------------------------------------------",
        "Other includes idle, iowait, steal, etc.",
        "Q: Return to main menu"};

    drawRealtimeFrame(lines);

    // ===== 5. SAVE CPU SAMPLE =====

    before = move(after);
  }
}

// =============================================================
// MENU 43 - PROCESS SCHEDULING POLICY
// KEEP ORIGINAL FUNCTION
// =============================================================

static string schedName(int policy) {
  switch (policy) {
  case SCHED_OTHER:
    return "SCHED_OTHER";

  case SCHED_FIFO:
    return "SCHED_FIFO";

  case SCHED_RR:
    return "SCHED_RR";

#ifdef SCHED_BATCH
  case SCHED_BATCH:
    return "SCHED_BATCH";
#endif

#ifdef SCHED_IDLE
  case SCHED_IDLE:
    return "SCHED_IDLE";
#endif

#ifdef SCHED_DEADLINE
  case SCHED_DEADLINE:
    return "SCHED_DEADLINE";
#endif

  default:
    return "OTHER/UNKNOWN";
  }
}

void showSchedulingInfo() {
  int pid = askPid();

  if (pid < 0) {
    return;
  }

  RichStat st = richStat(pid);

  if (!st.valid) {
    cout << "PID unavailable.\n";
    return;
  }

  errno = 0;

  int policy = sched_getscheduler(pid);

  if (policy == -1) {
    cout << "sched_getscheduler: " << strerror(errno) << "\n";

    return;
  }

  sched_param params{};

  if (sched_getparam(pid, &params) < 0) {
    cout << "sched_getparam: " << strerror(errno) << "\n";

    return;
  }

  errno = 0;

  int nice = getpriority(PRIO_PROCESS, pid);

  cout << "\nPID: " << pid;

  cout << "\nPolicy: " << schedName(policy & ~SCHED_RESET_ON_FORK);

  cout << "\nRT priority: " << params.sched_priority;

  cout << "\nKernel stat priority: " << st.priority;

  if (errno == 0) {
    cout << "\nNice: " << nice;
  } else {
    cout << "\nNice: unavailable (" << strerror(errno) << ")";
  }

  cout << "\nNote: Nice affects fair scheduling; "
          "RT priority is separate.\n";
}

// =============================================================
// MENU 44 - REALTIME ADVANCED PROCESS MEMORY
// =============================================================

void showAdvancedMemory() {
  // ===== 1. SELECT PID =====

  int pid = askPid();

  if (pid < 0) {
    return;
  }

  RichStat original = richStat(pid);

  if (!original.valid) {
    cout << "PID unavailable.\n";
    return;
  }

  RealtimeTerminal terminal;

  if (!terminal.active) {
    cout << "Interactive terminal required.\n";
    return;
  }

  // ===== 2. MEMORY FIELDS =====

  const vector<string> fields = {"VmSize",  "VmRSS",   "VmSwap",  "VmHWM",
                                 "RssAnon", "RssFile", "RssShmem"};

  unsigned long long scanCount = 0;

  // ===== 3. REALTIME LOOP =====

  while (true) {
    RichStat current = richStat(pid);

    if (!current.valid || current.starttime != original.starttime) {
      drawRealtimeFrame({"PROCESS MEMORY", "Process exited or PID was reused.",
                         "Q: Return to main menu"});

      while (!waitForQuitKey()) {
      }

      break;
    }

    // ===== 4. BUILD DISPLAY =====

    vector<string> lines = {
        "=======================================================",
        "             REALTIME PROCESS MEMORY",
        "=======================================================",
        "Time: " + getCurrentTimestamp() + " | Refresh: 1 second",
        "PID: " + to_string(pid) + " | Scan: " + to_string(++scanCount),
        "-------------------------------------------------------"};

    // ===== 5. SHOW MEMORY FIELDS =====

    for (const string &field : fields) {
      ostringstream row;

      row << left << setw(14) << field << ": " << readField(pid, field);

      lines.push_back(row.str());
    }

    lines.push_back("-------------------------------------------------------");

    lines.push_back("Minor faults : " + to_string(current.minflt));

    lines.push_back("Major faults : " + to_string(current.majflt));

    lines.push_back("Fault counts are cumulative since process start.");

    lines.push_back("Q: Return to main menu");

    drawRealtimeFrame(lines);

    if (waitForQuitKey()) {
      break;
    }
  }
}

// =============================================================
// MENU 45 - REALTIME ZOMBIE PROCESS DETECTION
// =============================================================

void detectZombies() {
  RealtimeTerminal terminal;

  if (!terminal.active) {
    cout << "Interactive terminal required.\n";
    return;
  }

  unsigned long long scanCount = 0;

  // ===== 1. REALTIME LOOP =====

  while (true) {
    auto allProcesses = captureIdentities();

    vector<string> zombieLines;

    int zombieCount = 0;

    // ===== 2. FIND ZOMBIE PROCESSES =====

    for (const auto &[identity, name] : allProcesses) {
      RichStat info = richStat(identity.first);

      if (!info.valid || info.starttime != identity.second ||
          info.state != 'Z') {
        continue;
      }

      zombieCount++;

      ostringstream row;

      row << "PID=" << identity.first << " PPID=" << info.ppid
          << " Name=" << name << " Parent=" << readField(info.ppid, "Name");

      zombieLines.push_back(row.str());
    }

    // ===== 3. BUILD DISPLAY =====

    vector<string> lines = {
        "=======================================================",
        "                REALTIME ZOMBIE MONITOR",
        "=======================================================",
        "Time: " + getCurrentTimestamp() + " | Refresh: 1 second",
        "Scan: " + to_string(++scanCount),
        "Zombie processes: " + to_string(zombieCount),
        "-------------------------------------------------------"};

    if (zombieLines.empty()) {
      lines.push_back("No zombie processes detected.");
    } else {
      lines.insert(lines.end(), zombieLines.begin(), zombieLines.end());
    }

    lines.push_back("-------------------------------------------------------");

    lines.push_back("A zombie has exited; SIGKILL cannot reap it.");

    lines.push_back("Q: Return to main menu");

    // ===== 4. REFRESH SAME SCREEN =====

    drawRealtimeFrame(lines);

    if (waitForQuitKey()) {
      break;
    }
  }
}

// =============================================================
// MENU 46 - PROCESS PERMISSION CHECK
// KEEP ORIGINAL FUNCTION
// =============================================================

void checkProcessPermission() {
  int pid = askPid();

  if (pid < 0) {
    return;
  }

  if (!processExists(pid)) {
    cout << "PID does not exist.\n";
    return;
  }

  // Signal 0 does not send a real signal.

  errno = 0;

  int rc = kill(pid, 0);

  int errorCode = errno;

  cout << "PID " << pid << " | EUID=" << geteuid()
       << " | Process UID: " << readField(pid, "Uid") << "\n";

  if (rc == 0) {
    cout << "kill(pid,0): permission check passed; "
            "no signal was sent.\n";
  } else {
    cout << "kill(pid,0): " << strerror(errorCode) << "\n";
  }

  errno = 0;

  int nice = getpriority(PRIO_PROCESS, pid);

  if (errno == 0) {
    cout << "Current Nice: " << nice << "\n";
  } else {
    cout << "Cannot read Nice: " << strerror(errno) << "\n";
  }

  cout << "This is a non-destructive check; "
          "it does not guarantee that Nice can be lowered.\n";
}

// =============================================================
// MENU 47 - REALTIME SINGLE PROCESS MONITOR
// =============================================================

void monitorOnePid() {
  // ===== 1. SELECT PID =====

  int pid = askPid();

  if (pid < 0) {
    return;
  }

  RichStat before = richStat(pid);

  if (!before.valid) {
    cout << "PID unavailable.\n";
    return;
  }

  // ===== 2. GET CLOCK TICKS PER SECOND =====

  long hz = sysconf(_SC_CLK_TCK);

  if (hz <= 0) {
    hz = 100;
  }

  RealtimeTerminal terminal;

  if (!terminal.active) {
    cout << "Interactive terminal required.\n";
    return;
  }

  auto lastTime = chrono::steady_clock::now();

  unsigned long long scanCount = 0;

  // ===== 3. REALTIME LOOP =====

  while (true) {
    if (waitForQuitKey()) {
      break;
    }

    RichStat after = richStat(pid);

    if (!after.valid || after.starttime != before.starttime) {
      drawRealtimeFrame({"REALTIME SINGLE PID MONITOR",
                         "Process exited or PID was reused.",
                         "Q: Return to main menu"});

      while (!waitForQuitKey()) {
      }

      break;
    }

    // ===== 4. CALCULATE CPU USAGE =====

    auto now = chrono::steady_clock::now();

    double elapsed = chrono::duration<double>(now - lastTime).count();

    U64 oldTicks = before.utime + before.stime;

    U64 newTicks = after.utime + after.stime;

    double cpuPercent = 0.0;

    if (elapsed > 0 && newTicks >= oldTicks) {
      cpuPercent = 100.0 * static_cast<double>(newTicks - oldTicks) /
                   static_cast<double>(hz) / elapsed;
    }

    // ===== 5. BUILD DISPLAY =====

    vector<string> lines = {
        "=======================================================",
        "                REALTIME SINGLE PID MONITOR",
        "=======================================================",
        "Time: " + getCurrentTimestamp() + " | Refresh: 1 second",
        "PID: " + to_string(pid) + " | Scan: " + to_string(++scanCount),
        "-------------------------------------------------------",
        "State       : " + string(1, after.state),
        "CPU usage   : " + percentageText(cpuPercent) + " (per logical CPU)",
        "VmRSS       : " + readField(pid, "VmRSS"),
        "VmSize      : " + readField(pid, "VmSize"),
        "VmSwap      : " + readField(pid, "VmSwap"),
        "Nice        : " + to_string(after.nice),
        "Minor faults: " + to_string(after.minflt),
        "Major faults: " + to_string(after.majflt),
        "-------------------------------------------------------",
        "Q: Return to main menu"};

    // ===== 6. UPDATE SAME SCREEN =====

    drawRealtimeFrame(lines);

    // ===== 7. SAVE CPU SAMPLE =====

    before = after;
    lastTime = now;
  }
}
