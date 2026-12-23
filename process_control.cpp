#include "linux_api.hpp"
#include <sys/stat.h>
bool getProcessNiceValue(int pid, int &niceValue) {


  // A successful getpriority call can also return -1.
  errno = 0;

  int value = getpriority(PRIO_PROCESS, pid);

  if (errno != 0) {
    return false;
  }

  niceValue = value;

  return true;
}
// ======================================================
// V10: SHOW PROCESS PRIORITY / NICE
// ======================================================

void showProcessPriority() {
  string pidText;

  cout << endl;
  cout << "Enter PID: ";

  cin >> pidText;

  // =========================================

  // =========================================

  if (!isNumber(pidText)) {
    cout << "Invalid PID. PID must contain only digits." << endl;

    return;
  }

  vector<ProcessInfo> snapshot = collectProcessSnapshot();

  int foundPid = -1;
  string processName;

  for (const auto &p : snapshot) {
    if (to_string(p.pid) == pidText) {
      foundPid = p.pid;
      processName = p.name;

      break;
    }
  }

  if (foundPid == -1) {
    cout << "PID " << pidText << " not found." << endl;

    return;
  }

  // =========================================

  // =========================================

  int niceValue = 0;

  if (!getProcessNiceValue(foundPid, niceValue)) {
    cout << "Failed to read priority for PID " << foundPid << ": "
         << strerror(errno) << endl;

    return;
  }

  // =========================================

  // =========================================

  cout << endl;

  cout << "========================================" << endl;

  cout << "        PROCESS PRIORITY" << endl;

  cout << "========================================" << endl;

  cout << "PID        : " << foundPid << endl;

  cout << "Name       : " << processName << endl;

  cout << "Nice Value : " << niceValue << endl;

  cout << "Range      : -20 to 19" << endl;

  cout << "========================================" << endl;
}
// ===== V11: FORWARD DECLARATION =====
void writeLog(const string &action, const string &status, const string &detail);
// ======================================================
// V10.2: CHANGE PROCESS NICE VALUE
// ======================================================

static string niceIdentity(int pid) {
  ifstream file("/proc/" + to_string(pid) + "/stat");
  string line;
  if (!getline(file, line) || line.rfind(')') == string::npos)
    return "";
  istringstream in(line.substr(line.rfind(')') + 1));
  for (int j = 3; j <= 22; j++)
    if (!(in >> line))
      return "";
  return line;
}
void changeProcessNiceValue() {
  string pidText;

  cout << endl;
  cout << "Enter PID: ";
  cin >> pidText;

  // =========================================

  // =========================================

  if (!isNumber(pidText)) {
    cout << "Invalid PID. PID must contain only digits." << endl;

    return;
  }

  // =========================================

  // =========================================

  vector<ProcessInfo> snapshot = collectProcessSnapshot();

  int foundPid = -1;
  string processName;

  for (const auto &p : snapshot) {
    if (to_string(p.pid) == pidText) {
      foundPid = p.pid;
      processName = p.name;
      break;
    }
  }

  if (foundPid == -1) {
    cout << "PID " << pidText << " not found." << endl;

    return;
  }

  // =========================================

  // =========================================

  string identity = niceIdentity(foundPid);
  int oldNice = 0;

  if (!getProcessNiceValue(foundPid, oldNice)) {
    cout << "Failed to read current nice value: " << strerror(errno) << endl;

    return;
  }

  cout << endl;

  cout << "Process      : " << processName << endl;

  cout << "PID          : " << foundPid << endl;

  cout << "Current Nice : " << oldNice << endl;

  // =========================================

  // =========================================

  string newNiceText;

  cout << "Enter new nice value (-20 to 19): ";

  cin >> newNiceText;

  bool validNice = true;

  int startIndex = 0;

  if (!newNiceText.empty() && newNiceText[0] == '-') {
    startIndex = 1;
  }

  if (newNiceText.empty() ||
      startIndex == static_cast<int>(newNiceText.size())) {
    validNice = false;
  }

  for (int i = startIndex; i < static_cast<int>(newNiceText.size()); i++) {
    if (!isdigit(static_cast<unsigned char>(newNiceText[i]))) {
      validNice = false;
      break;
    }
  }


  if (newNiceText.size() > 3) {
    validNice = false;
  }

  if (!validNice) {
    cout << "Invalid nice value." << endl;

    return;
  }

  int newNice = stoi(newNiceText);

  if (newNice < -20 || newNice > 19) {
    cout << "Invalid nice value. Valid range is -20 to 19." << endl;

    return;
  }

  // =========================================

  // =========================================

  // A successful getpriority call can also return -1.
  errno = 0;

  cout << "Confirm by entering the PID again: ";
  string confirm;
  cin >> confirm;
  if (foundPid <= 1 || identity.empty() || confirm != to_string(foundPid) ||
      niceIdentity(foundPid) != identity) {
    cout << "Cancelled." << endl;
    return;
  }
  if (setpriority(PRIO_PROCESS, foundPid, newNice) == -1) {
    cout << "Failed to change nice value: " << strerror(errno) << endl;
    // ===== V11: LOG CHANGE NICE FAILED =====
    writeLog("CHANGE_NICE", "FAILED",
             "PID=" + to_string(foundPid) + " OldNice=" + to_string(oldNice) +
                 " RequestedNice=" + to_string(newNice) +
                 " Error=" + string(strerror(errno)));
    return;
  }

  // =========================================

  // =========================================

  int updatedNice = 0;

  if (!getProcessNiceValue(foundPid, updatedNice)) {
    cout << "Nice value changed, but failed to read the new value." << endl;

    return;
  }

  // =========================================

  // =========================================

  cout << endl;

  cout << "========================================" << endl;

  cout << "       NICE VALUE UPDATED" << endl;

  cout << "========================================" << endl;

  cout << "PID       : " << foundPid << endl;

  cout << "Name      : " << processName << endl;

  cout << "Old Nice  : " << oldNice << endl;

  cout << "New Nice  : " << updatedNice << endl;

  cout << "========================================" << endl;
  // ===== V11: LOG CHANGE NICE SUCCESS =====
  writeLog("CHANGE_NICE", "SUCCESS",
           "PID=" + to_string(foundPid) + " Name=" + processName + " OldNice=" +
               to_string(oldNice) + " NewNice=" + to_string(updatedNice));
}
// ======================================================
// V11: GET CURRENT DATE AND TIME
// ======================================================

#include "proc.hpp"
namespace et {
void control(int sig) {
#if defined(SYS_pidfd_open) && defined(SYS_pidfd_send_signal)
  int pid = number("PID", 0, 2, INT_MAX);
  require(pid != getpid());
  int fd = syscall(SYS_pidfd_open, pid, 0);
  if (fd < 0)
    throw runtime_error("Cannot open pidfd");
  struct Close {
    int f;
    ~Close() { close(f); }
  } guard{fd};
  auto p = readStat("/proc/" + to_string(pid));
  require(p.pid == pid);
  cout << p.name << " PID " << pid << " signal " << sig << "\n";
  if (ask("Re-enter PID to send or press Enter to cancel") != to_string(pid))
    return;
  if (syscall(SYS_pidfd_send_signal, fd, sig, nullptr, 0) < 0)
    throw runtime_error("Signal failed. Check PID and permissions");
  cout << "Signal sent. Check status with option 47.\n";
  ofstream("signal.log", ios::app)
      << time(nullptr) << " " << pid << " " << p.start << " " << sig << "\n";
#else
  (void)sig;
  throw runtime_error("Linux pidfd support required");
#endif
}

} // namespace et
namespace et {
void affinity() {
  int pid =
      number("TID or PID (one thread only)", getpid(), 2, INT_MAX);
  string base = "/proc/" + to_string(pid);
  auto p = readStat(base);
  cpu_set_t mask;
  CPU_ZERO(&mask);
  if (!p.pid || sched_getaffinity(pid, sizeof mask, &mask))
    throw runtime_error("Cannot read CPU mask");
  cout << p.name << "  Allowed CPUs ";
  for (int i = 0; i < CPU_SETSIZE; i++)
    if (CPU_ISSET(i, &mask))
      cout << i << " ";
  cout << "\n";
  string s = ask("New CPU list or Enter to inspect only");
  if (s.empty())
    return;
  auto cores = numbers(s);
  CPU_ZERO(&mask);
  for (int i : cores) {
    require(i < CPU_SETSIZE);
    CPU_SET(i, &mask);
  }
  if (ask("Confirm TID") != to_string(pid))
    return;
  require(readStat(base).start == p.start);
  if (sched_setaffinity(pid, sizeof mask, &mask))
    throw runtime_error(strerror(errno));
  cout << "Affinity updated\n";
}
void listCg() {
  ifstream f("/proc/self/cgroup");
  string line;
  while (getline(f, line))
    cout << line << "\n";
  // Write only to a delegated existing test group.
  string name =
      ask("Immediate subgroup in /sys/fs/cgroup or Enter for root");
  require(
      name.find_first_not_of(
          "0123456789abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ_-") ==
      string::npos);
  string base = "/sys/fs/cgroup/" + name + "/";
  for (string key : {"cpu.max", "memory.max", "memory.current", "pids.max",
                     "cgroup.procs"}) {
    ifstream file(base + key);
    if (getline(file, line))
      cout << key << " " << line << "\n";
  }
  if (name.empty())
    return;
  struct stat info{};
  require(!stat(base.c_str(), &info) && info.st_uid == geteuid() &&
          geteuid() != 0);
  ifstream members(base + "cgroup.procs");
  require(members.good());
  if (getline(members, line))
    throw runtime_error("Limits apply only to empty test groups");
  int q = number("CPU quota as % of one core (0 to skip)", 0, 0, 1000);
  if (q && ask("Re-enter group name to write cpu.max") == name) {
    ofstream o(base + "cpu.max");
    o << q * 1000 << " 100000" << endl;
    if (!o)
      throw runtime_error("Cannot write cpu.max");
    cout << "Updated cpu.max\n";
  }
}
} // namespace et
