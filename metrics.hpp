#pragma once
#include "proc.hpp"
namespace et {
using Counts = vector<long long>;
using Counters = map<string, Counts>;
struct Info {
  long long rss = -1;
  int threads = 0, uid = -1;
  string state = "?";
};
Info status(int pid);
void delta(const Table &, Table &, double);
Counters cores(), disks(), interfaces(), swapping();
void printCores(const Counters &, const Counters &);
void printDisk(const Counters &, const Counters &, double);
void printNet(const Counters &, const Counters &, double);
void printSwap(const Counters &, const Counters &, double);
void pressure();
void memory();
void volumes();
void workload();
void trends(const map<Id, long long> &);
void processes(const Table &, const Table &, double);
Counts procIO(int);
string clean(string);
} // namespace et
