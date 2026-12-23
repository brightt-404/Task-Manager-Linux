#include "linux_api.hpp"
struct FileDescriptorInfo {
  int fd;
  string type;
  string target;
};

// ======================================================
// V12.1: CLASSIFY FILE DESCRIPTOR
// ======================================================

string classifyFileDescriptor(const string &target) {
  if (target.rfind("socket:[", 0) == 0) {
    return "SOCKET";
  }

  if (target.rfind("pipe:[", 0) == 0) {
    return "PIPE";
  }

  if (target.rfind("anon_inode:", 0) == 0 ||
      target.rfind("anon_inode:[", 0) == 0) {
    return "ANON_INODE";
  }

  if (target.rfind("/dev/pts/", 0) == 0) {
    return "TERMINAL";
  }

  if (target.rfind("/dev/", 0) == 0) {
    return "DEVICE";
  }

  return "FILE";
}

// ======================================================
// V12.1: READ /proc/PID/fd
// ======================================================

bool readProcessFileDescriptors(int pid,
                                vector<FileDescriptorInfo> &descriptors) {
  string fdPath = "/proc/" + to_string(pid) + "/fd";

  error_code ec;

  if (!fs::exists(fdPath, ec)) {
    return false;
  }

  fs::directory_iterator it(fdPath, ec);

  fs::directory_iterator end;

  if (ec) {
    return false;
  }

  while (it != end) {
    string fdText = it->path().filename().string();

    if (isNumber(fdText)) {
      FileDescriptorInfo info;

      info.fd = stoi(fdText);

      error_code linkError;

      fs::path targetPath = fs::read_symlink(it->path(), linkError);

      if (linkError) {
        info.target = "Unavailable";

        info.type = "UNKNOWN";
      } else {
        info.target = targetPath.string();

        info.type = classifyFileDescriptor(info.target);
      }

      descriptors.push_back(info);
    }

    it.increment(ec);

    if (ec) {
      break;
    }
  }

  sort(descriptors.begin(), descriptors.end(),
       [](const FileDescriptorInfo &a, const FileDescriptorInfo &b) {
         return a.fd < b.fd;
       });

  return true;
}

// ======================================================
// V12.1: SHOW OPEN FILE DESCRIPTORS BY PID
// ======================================================

void showOpenFileDescriptorsByPid() {
  string pidText;

  cout << endl;
  cout << "Enter PID: ";
  cin >> pidText;

  // =========================================

  // =========================================

  if (!isNumber(pidText)) {
    cout << "Invalid PID. PID must contain only digits." << endl;

    writeLog("PROCESS_FD", "FAILED", "Invalid PID input: " + pidText);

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

    writeLog("PROCESS_FD", "FAILED", "PID not found: " + pidText);

    return;
  }

  // =========================================

  // =========================================

  vector<FileDescriptorInfo> descriptors;

  if (!readProcessFileDescriptors(foundPid, descriptors)) {
    cout << "Unable to read /proc/" << foundPid << "/fd." << endl;

    cout << "The process may have ended or access may be denied." << endl;

    writeLog("PROCESS_FD", "FAILED",
             "Cannot read file descriptors for PID=" + to_string(foundPid));

    return;
  }

  // =========================================

  // =========================================

  cout << endl;

  cout << "============================================================"
       << endl;

  cout << "              OPEN FILE DESCRIPTORS" << endl;

  cout << "============================================================"
       << endl;

  cout << "PID   : " << foundPid << endl;

  cout << "Name  : " << processName << endl;

  cout << "Total : " << descriptors.size() << " file descriptors" << endl;

  cout << endl;

  cout << left << setw(8) << "FD" << setw(15) << "TYPE"
       << "TARGET" << endl;

  cout << string(80, '-') << endl;

  for (const auto &fd : descriptors) {
    cout << left << setw(8) << fd.fd << setw(15) << fd.type << fd.target
         << endl;
  }

  cout << string(80, '-') << endl;

  cout << "Total Open FD: " << descriptors.size() << endl;

  cout << "============================================================"
       << endl;

  // =========================================

  // =========================================

  writeLog("PROCESS_FD", "SUCCESS",
           "PID=" + to_string(foundPid) + " Name=" + processName +
               " TotalFD=" + to_string(descriptors.size()));
}
// ======================================================
// V12.2: FILE DESCRIPTOR DETAILS
// ======================================================

struct FileDescriptorDetail {
  int fd = -1;

  string type;
  string target;

  string position = "Unavailable";
  string flags = "Unavailable";
  string mountId = "Unavailable";
  string inode = "Unavailable";

  vector<string> extraInfo;
};

// ======================================================
// V12.2: READ /proc/PID/fdinfo/FD
// ======================================================

bool readFileDescriptorDetail(int pid, int fd, FileDescriptorDetail &detail) {
  // =========================================

  // =========================================

  string fdLinkPath = "/proc/" + to_string(pid) + "/fd/" + to_string(fd);

  error_code linkError;

  fs::path targetPath = fs::read_symlink(fdLinkPath, linkError);

  if (linkError) {
    return false;
  }

  detail.fd = fd;

  detail.target = targetPath.string();

  detail.type = classifyFileDescriptor(detail.target);

  // =========================================

  // =========================================

  string fdInfoPath = "/proc/" + to_string(pid) + "/fdinfo/" + to_string(fd);

  ifstream file(fdInfoPath);

  if (!file.is_open()) {
    return false;
  }

  string line;

  while (getline(file, line)) {
    if (line.rfind("pos:", 0) == 0) {
      detail.position = getValue(line);
    }

    else if (line.rfind("flags:", 0) == 0) {
      detail.flags = getValue(line);
    }

    else if (line.rfind("mnt_id:", 0) == 0) {
      detail.mountId = getValue(line);
    }

    else if (line.rfind("ino:", 0) == 0) {
      detail.inode = getValue(line);
    }

    else {
      
      // eventfd, epoll, io_uring...
      
      detail.extraInfo.push_back(line);
    }
  }

  return true;
}

// ======================================================
// V12.2: SHOW FILE DESCRIPTOR DETAILS
// ======================================================

void showFileDescriptorDetails() {
  string pidText;

  cout << endl;
  cout << "Enter PID: ";
  cin >> pidText;

  // =========================================

  // =========================================

  if (!isNumber(pidText)) {
    cout << "Invalid PID. PID must contain only digits." << endl;

    writeLog("FD_DETAILS", "FAILED", "Invalid PID input: " + pidText);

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

    writeLog("FD_DETAILS", "FAILED", "PID not found: " + pidText);

    return;
  }

  // =========================================

  // =========================================

  string fdText;

  cout << "Enter File Descriptor (FD): ";

  cin >> fdText;

  if (!isNumber(fdText)) {
    cout << "Invalid FD. FD must contain only digits." << endl;

    writeLog("FD_DETAILS", "FAILED", "Invalid FD input: " + fdText);

    return;
  }

  // =========================================

  // =========================================

  string maxIntText = to_string(numeric_limits<int>::max());

  if (fdText.size() > maxIntText.size() ||

      (fdText.size() == maxIntText.size() && fdText > maxIntText)) {
    cout << "FD value is too large." << endl;

    writeLog("FD_DETAILS", "FAILED", "FD out of range: " + fdText);

    return;
  }

  int fd = stoi(fdText);

  // =========================================

  // =========================================

  FileDescriptorDetail detail;

  if (!readFileDescriptorDetail(foundPid, fd, detail)) {
    cout << "Unable to read FD " << fd << " for PID " << foundPid << "."
         << endl;

    cout << "The FD may not exist, may have closed, "
         << "or access may be denied." << endl;

    writeLog("FD_DETAILS", "FAILED",
             "PID=" + to_string(foundPid) + " FD=" + to_string(fd) +
                 " cannot be read");

    return;
  }

  // =========================================

  // =========================================

  cout << endl;

  cout << "============================================================"
       << endl;

  cout << "               FILE DESCRIPTOR DETAILS" << endl;

  cout << "============================================================"
       << endl;

  cout << "PID        : " << foundPid << endl;

  cout << "Process    : " << processName << endl;

  cout << "FD         : " << detail.fd << endl;

  cout << "Type       : " << detail.type << endl;

  cout << "Target     : " << detail.target << endl;

  cout << "Position   : " << detail.position << endl;

  cout << "Flags      : " << detail.flags << endl;

  cout << "Mount ID   : " << detail.mountId << endl;

  cout << "Inode      : " << detail.inode << endl;

  // =========================================

  // =========================================

  if (!detail.extraInfo.empty()) {
    cout << endl;

    cout << "Additional fdinfo:" << endl;

    for (const auto &line : detail.extraInfo) {
      cout << "  " << line << endl;
    }
  }

  cout << "============================================================"
       << endl;

  // =========================================

  // =========================================

  writeLog("FD_DETAILS", "SUCCESS",
           "PID=" + to_string(foundPid) + " FD=" + to_string(fd) +
               " Type=" + detail.type);
}
// ======================================================
// V12.3: FILE DESCRIPTOR STATISTICS
// ======================================================

void showFileDescriptorStatistics() {
  string pidText;

  cout << endl;
  cout << "Enter PID: ";
  cin >> pidText;

  // =========================================

  // =========================================

  if (!isNumber(pidText)) {
    cout << "Invalid PID. PID must contain only digits." << endl;

    writeLog("FD_STATISTICS", "FAILED", "Invalid PID input: " + pidText);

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

    writeLog("FD_STATISTICS", "FAILED", "PID not found: " + pidText);

    return;
  }

  // =========================================

  // =========================================

  vector<FileDescriptorInfo> descriptors;

  if (!readProcessFileDescriptors(foundPid, descriptors)) {
    cout << "Unable to read file descriptors for PID " << foundPid << "."
         << endl;

    writeLog("FD_STATISTICS", "FAILED",
             "Cannot read FD list for PID=" + to_string(foundPid));

    return;
  }

  // =========================================

  // =========================================

  int fileCount = 0;
  int socketCount = 0;
  int pipeCount = 0;
  int terminalCount = 0;
  int deviceCount = 0;
  int anonInodeCount = 0;
  int unknownCount = 0;

  for (const auto &fd : descriptors) {
    if (fd.type == "FILE") {
      fileCount++;
    }

    else if (fd.type == "SOCKET") {
      socketCount++;
    }

    else if (fd.type == "PIPE") {
      pipeCount++;
    }

    else if (fd.type == "TERMINAL") {
      terminalCount++;
    }

    else if (fd.type == "DEVICE") {
      deviceCount++;
    }

    else if (fd.type == "ANON_INODE") {
      anonInodeCount++;
    }

    else {
      unknownCount++;
    }
  }

  // =========================================

  // =========================================

  cout << endl;

  cout << "============================================================"
       << endl;

  cout << "            FILE DESCRIPTOR STATISTICS" << endl;

  cout << "============================================================"
       << endl;

  cout << "PID          : " << foundPid << endl;

  cout << "Process      : " << processName << endl;

  cout << "Total FD     : " << descriptors.size() << endl;

  cout << "Files        : " << fileCount << endl;

  cout << "Sockets      : " << socketCount << endl;

  cout << "Pipes        : " << pipeCount << endl;

  cout << "Terminals    : " << terminalCount << endl;

  cout << "Devices      : " << deviceCount << endl;

  cout << "Anon Inodes  : " << anonInodeCount << endl;

  cout << "Unknown      : " << unknownCount << endl;

  cout << "============================================================"
       << endl;

  // =========================================

  // =========================================

  writeLog("FD_STATISTICS", "SUCCESS",
           "PID=" + to_string(foundPid) +
               " TotalFD=" + to_string(descriptors.size()) + " Files=" +
               to_string(fileCount) + " Sockets=" + to_string(socketCount) +
               " Pipes=" + to_string(pipeCount));
}
// ======================================================
// V13: PERFORMANCE HISTORY
// ======================================================
