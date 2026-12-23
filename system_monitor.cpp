#include "linux_api.hpp"
void getMemoryInfo(long long &memTotal, long long &memAvailable,
                   long long &swapTotal, long long &swapFree) {
  ifstream file("/proc/meminfo");

  string line;

  memTotal = 0;
  memAvailable = 0;
  swapTotal = 0;
  swapFree = 0;

  while (getline(file, line)) {
    istringstream iss(line);

    string key;
    long long value;

    iss >> key >> value;

    if (key == "MemTotal:")
      memTotal = value;

    else if (key == "MemAvailable:")
      memAvailable = value;

    else if (key == "SwapTotal:")
      swapTotal = value;

    else if (key == "SwapFree:")
      swapFree = value;
  }
}
CpuTimes readCpuTimes() {
  ifstream file("/proc/stat");

  string line;
  getline(file, line);

  istringstream iss(line);

  string cpu;

  unsigned long long user = 0;
  unsigned long long nice = 0;
  unsigned long long system = 0;
  unsigned long long idle = 0;
  unsigned long long iowait = 0;
  unsigned long long irq = 0;
  unsigned long long softirq = 0;
  unsigned long long steal = 0;

  iss >> cpu >> user >> nice >> system >> idle >> iowait >> irq >> softirq >>
      steal;

  CpuTimes times;

  times.idle = idle + iowait;

  times.total = user + nice + system + idle + iowait + irq + softirq + steal;

  return times;
}
double getCpuUsage() {
  CpuTimes first = readCpuTimes();

  this_thread::sleep_for(chrono::milliseconds(500));

  CpuTimes second = readCpuTimes();

  unsigned long long totalDelta = second.total - first.total;

  unsigned long long idleDelta = second.idle - first.idle;

  if (totalDelta == 0)
    return 0.0;

  return 100.0 * (totalDelta - idleDelta) / totalDelta;
}
string getUptime() {
  ifstream file("/proc/uptime");

  double uptimeSeconds = 0;

  file >> uptimeSeconds;

  long long totalSeconds = static_cast<long long>(uptimeSeconds);

  long long days = totalSeconds / 86400;

  long long hours = (totalSeconds % 86400) / 3600;

  long long minutes = (totalSeconds % 3600) / 60;

  long long seconds = totalSeconds % 60;

  ostringstream result;

  if (days > 0)
    result << days << "d ";

  result << setfill('0') << setw(2) << hours << ":" << setw(2) << minutes << ":"
         << setw(2) << seconds;

  return result.str();
}
void getLoadAverage(double &load1, double &load5, double &load15) {
  ifstream file("/proc/loadavg");

  file >> load1 >> load5 >> load15;
}
int countProcesses() {
  int count = 0;

  for (const auto &entry : fs::directory_iterator("/proc")) {
    string name = entry.path().filename().string();

    if (isNumber(name))
      count++;
  }

  return count;
}
void realtimeSystemMonitor() {
  int refreshCount;

  cout << "Enter number of refreshes: ";
  cin >> refreshCount;

  if (refreshCount <= 0) {
    cout << "Invalid refresh count." << endl;
    return;
  }

  for (int i = 1; i <= refreshCount; i++) {
    // Clear terminal before refresh
    cout << "\033[2J\033[H" << flush;

    long long memTotal = 0;
    long long memAvailable = 0;
    long long swapTotal = 0;
    long long swapFree = 0;

    getMemoryInfo(memTotal, memAvailable, swapTotal, swapFree);

    double ramUsed = memTotal - memAvailable;

    double swapUsed = swapTotal - swapFree;

    double ramTotalGB = memTotal / 1024.0 / 1024.0;

    double ramUsedGB = ramUsed / 1024.0 / 1024.0;

    double swapTotalGB = swapTotal / 1024.0 / 1024.0;

    double swapUsedGB = swapUsed / 1024.0 / 1024.0;

    // Measure CPU between two timestamps
    CpuTimes first = readCpuTimes();

    this_thread::sleep_for(chrono::milliseconds(500));

    CpuTimes second = readCpuTimes();

    unsigned long long totalDelta = second.total - first.total;

    unsigned long long idleDelta = second.idle - first.idle;

    double cpuUsage = 0.0;

    if (totalDelta > 0) {
      cpuUsage = 100.0 * (totalDelta - idleDelta) / totalDelta;
    }

    double load1 = 0;
    double load5 = 0;
    double load15 = 0;

    getLoadAverage(load1, load5, load15);

    string uptime = getUptime();

    int totalProcesses = countProcesses();

    cout << fixed << setprecision(2);

    cout << "========== REALTIME SYSTEM MONITOR ==========" << endl;

    cout << "Refresh      : " << i << " / " << refreshCount << endl;

    cout << "CPU Usage    : " << cpuUsage << "%" << endl;

    cout << "RAM          : " << ramUsedGB << " / " << ramTotalGB << " GiB"
         << endl;

    cout << "Swap         : " << swapUsedGB << " / " << swapTotalGB << " GiB"
         << endl;

    cout << "Uptime       : " << uptime << endl;

    cout << "Load Avg     : " << load1 << " " << load5 << " " << load15 << endl;

    cout << "Processes    : " << totalProcesses << endl;

    // Wait for the next refresh
    if (i < refreshCount) {
      this_thread::sleep_for(chrono::milliseconds(500));
    }
  }

  cout << "\nRealtime monitoring finished." << endl;
}
// ======================================================
// V7: COLLECT REALTIME PROCESS SNAPSHOT
// ======================================================

#include "project.hpp"
#include <climits>
#include <csignal>
#include <ctime>
#include <fcntl.h>
#include <filesystem>
#include <sys/syscall.h>
#include <thread>
#include <unistd.h>
namespace et {
namespace fs = std::filesystem;
using Id = pair<int, long long>;
using Clock = chrono::steady_clock;
struct Proc {
  int pid = 0, ppid = 0;
  string name;
  long long ticks = 0, start = 0;
  double cpu = 0;
};
using Table = map<int, Proc>;
Proc readStat(string base) {
  ifstream f(base + "/stat");
  string line;
  if (!getline(f, line))
    return {};
  size_t a = line.find('('), b = line.rfind(')');
  if (b == string::npos || a >= b)
    return {};
  Proc p;
  istringstream(line) >> p.pid;
  p.name = line.substr(a + 1, b - a - 1);
  for (char &c : p.name)
    if ((unsigned char)c < 32 || c == 127)
      c = '?';
  istringstream in(line.substr(b + 1));
  string field;
  for (int j = 3; j <= 22; j++) {
    if (j == 4)
      in >> p.ppid;
    else if (j == 14 || j == 15) {
      long long x = 0;
      in >> x;
      p.ticks += x;
    } else if (j == 22)
      in >> p.start;
    else
      in >> field;
    if (!in)
      return {};
  }
  return p;
}
Table collect(string dir = "/proc") {
  Table t;
  error_code e;
  for (fs::directory_iterator it(dir, e), end; it != end && !e;
       it.increment(e)) {
    auto path = it->path();
    if (!isdigit((unsigned char)path.filename().string()[0]))
      continue;
    Proc p = readStat(path);
    if (p.pid > 0)
      t[p.pid] = p;
  }
  return t;
}
void delta(const Table &old, Table &now, double secs) {
  for (auto &[id, p] : now) {
    auto it = old.find(id);
    if (it != old.end() && it->second.start == p.start && secs > 0)
      p.cpu = 100. * max(0LL, p.ticks - it->second.ticks) /
              sysconf(_SC_CLK_TCK) / secs;
  }
}
Table sample(string dir = "/proc") {
  auto a = collect(dir);
  auto t = Clock::now();
  this_thread::sleep_for(chrono::milliseconds(500));
  auto b = collect(dir);
  delta(a, b, chrono::duration<double>(Clock::now() - t).count());
  return b;
}
struct Stats {
  long long all = 0, idle = 0;
  double ram = 0;
};
Stats stats() {
  Stats s;
  ifstream f("/proc/stat");
  string k;
  f >> k;
  for (int i = 0; i < 8; i++) {
    long long x;
    if (!(f >> x))
      throw runtime_error("Cannot read /proc/stat");
    s.all += x;
    if (i == 3 || i == 4)
      s.idle += x;
  }
  ifstream mem("/proc/meminfo");
  string line;
  double total = 0, free = 0;
  while (getline(mem, line)) {
    istringstream in(line);
    in >> k;
    if (k == "MemTotal:")
      in >> total;
    if (k == "MemAvailable:")
      in >> free;
  }
  require(total > 0);
  s.ram = 100 * (1 - free / total);
  return s;
}
void monitor(int seconds) {
  auto last = collect();
  auto a = stats();
  auto t = Clock::now();
  Detector cpu, ram;
  ofstream file("session.csv");
  if (!file)
    throw runtime_error("Cannot write session.csv");
  file << "second,cpu,ram,ewma_cpu,z_cpu,cusum_cpu,top_pid,top_cpu,cpu_alert,"
          "ram_alert,starttime,cpu_slope\n";
  cout << "Seconds  CPU%    RAM%    EWMA    Z       CUSUM    Top PID (100% = "
          "one core)\n";
  for (int i = 1; i <= seconds; i++) {
    this_thread::sleep_until(t + chrono::seconds(1));
    auto now = collect();
    auto b = stats();
    auto tick = Clock::now();
    delta(last, now, chrono::duration<double>(tick - t).count());
    auto d = b.all - a.all;
    require(d > 0);
    double x = clamp(100. * (1. - double(b.idle - a.idle) / d), 0., 100.);
    Analysis c = cpu.update(x), m = ram.update(b.ram);
    Proc top;
    for (auto &[id, p] : now)
      if (p.cpu > top.cpu)
        top = p;
    cout << left << setw(7) << i << setw(8) << x << setw(8) << b.ram << setw(8)
         << c.ewma << setw(8) << c.z << setw(9) << c.cusum;
    if (top.pid)
      cout << top.pid << " " << top.name << " " << top.cpu << "%";
    else
      cout << "—";
    if (c.alert)
      cout << "  CPU ↑ check threads and load before changing nice";
    if (m.alert)
      cout << "  RAM ↑ check PSS and swap";
    cout << endl;
    file << i << ',' << x << ',' << b.ram << ',' << c.ewma << ',' << c.z << ','
         << c.cusum << ',' << top.pid << ',' << top.cpu << ',' << c.alert << ','
         << m.alert << "," << top.start << "," << c.slope << endl;
    last = move(now);
    a = b;
    t = tick;
  }
}
} // namespace et
namespace et {
// Tab separated samples exclude commands and environment from the
// dashboard.
}
