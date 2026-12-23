#pragma once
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
Proc readStat(string);
Table collect(string dir = "/proc");
Table sample(string dir = "/proc");
} // namespace et
