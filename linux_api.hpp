#pragma once
#include <algorithm>
#include <cctype>
#include <cerrno>
#include <chrono>
#include <climits>
#include <cmath>
#include <csignal>
#include <cstring>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <limits>
#include <map>
#include <sched.h>
#include <set>
#include <sstream>
#include <string>
#include <sys/ioctl.h>
#include <sys/resource.h>
#include <sys/types.h>
#include <termios.h>
#include <thread>
#include <unistd.h>
#include <unordered_map>
#include <vector>
using namespace std;
namespace fs = std::filesystem;

#include "project.hpp"
struct CpuTimes {
  unsigned long long idle;
  unsigned long long total;
};

struct ProcessInfo {
  int pid;
  string name;

  double cpuPercent;
  double memPercent;

  string state;

  int ppid;
  int threads;

  long long ramKB;
};
struct PerformanceSample {
  string timestamp;

  double cpuPercent = 0.0;

  double ramPercent = 0.0;
  double ramUsedGB = 0.0;
  double ramTotalGB = 0.0;

  double swapPercent = 0.0;
  double swapUsedGB = 0.0;
  double swapTotalGB = 0.0;

  double load1 = 0.0;
  double load5 = 0.0;
  double load15 = 0.0;

  int processCount = 0;
};

// ======================================================
// V13: HISTORY STORAGE
// ======================================================

struct ResourceAlert {
  string timestamp;

  int pid = -1;

  string processName;

  string resource;

  double value = 0.0;

  double threshold = 0.0;
};

// ======================================================
// V15: ALERT HISTORY STORAGE
// ======================================================

extern vector<PerformanceSample> performanceHistory;
extern vector<ResourceAlert> resourceAlertHistory;
bool isNumber(const string &str);
string getValue(const string &line);
void getMemoryInfo(long long &memTotal, long long &memAvailable,
                   long long &swapTotal, long long &swapFree);
CpuTimes readCpuTimes();
double getCpuUsage();
string getUptime();
void getLoadAverage(double &load1, double &load5, double &load15);
int countProcesses();
bool readProcessCpuTime(const string &pid, unsigned long long &cpuTime);
unordered_map<string, unsigned long long> readAllProcessCpuTimes();
void printProcessHeader();
void printProcess(const ProcessInfo &p);
const ProcessInfo *findProcessByPid(const vector<ProcessInfo> &processes,
                                    int pid);
const ProcessInfo *findProcessByPidText(const vector<ProcessInfo> &processes,
                                        const string &pidText);
void printSubtreeRecursive(const vector<ProcessInfo> &processes, int pid,
                           int level);
void printFullProcessTree(const vector<ProcessInfo> &processes);
void printParentChain(const vector<ProcessInfo> &processes, int pid);
void printDirectChildren(const vector<ProcessInfo> &processes, int parentPid);
void realtimeSystemMonitor();
vector<ProcessInfo> collectProcessSnapshot();
void realtimeProcessMonitor();
string readProcessStatusField(int pid, const string &fieldName);
string readProcessCommandLine(int pid);
string readProcessLink(const string &path);
void printProcessDetails(int pid);
void showProcessDetailsByPid();
bool getProcessNiceValue(int pid, int &niceValue);
void showProcessPriority();
void changeProcessNiceValue();
string getCurrentTimestamp();
void writeLog(const string &action, const string &status, const string &detail);
void showActivityLog();
string classifyFileDescriptor(const string &target);
struct FileDescriptorInfo;
struct FileDescriptorDetail;
bool readProcessFileDescriptors(int pid,
                                vector<FileDescriptorInfo> &descriptors);
void showOpenFileDescriptorsByPid();
bool readFileDescriptorDetail(int pid, int fd, FileDescriptorDetail &detail);
void showFileDescriptorDetails();
void showFileDescriptorStatistics();
bool parsePositiveInteger(const string &text, int &value);
PerformanceSample collectPerformanceSample();
void recordPerformanceHistory();
void showPerformanceHistory();
void exportPerformanceHistoryToCSV();
void exportPerformanceHistoryToJSON();
bool parseDoubleInRange(const string &text, double minValue, double maxValue,
                        double &result);
void addResourceAlert(const ProcessInfo &process, const string &resource,
                      double value, double threshold);
void monitorResourceAlerts();
void showResourceAlertHistory();
void generateSystemSummaryReport();
void monitorPerCoreCpu();
void watchProcessLifecycle();
void showStateStatistics();
void monitorProcessIo();
void monitorCpuUserSystem();
void showSchedulingInfo();
void showAdvancedMemory();
void detectZombies();
void checkProcessPermission();
void monitorOnePid();
