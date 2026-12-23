#include "metrics.hpp"
int main() {
  using namespace et;
  require(clean("a\tb") == "a b");
  auto self = readStat("/proc/self");
  require(self.pid == getpid());
  require(status(getpid()).threads > 0);
  auto [s, r] = fit({0, 1, 2}, {1, 3, 5});
  require(s == 2 && r == 1);
  Table prev, now;
  prev[1].start = 7;
  now[1].start = 8;
  now[1].ticks = 100;
  delta(prev, now, 1);
  require(now[1].cpu == 0);
  now[1].start = 7;
  now[1].ticks = sysconf(_SC_CLK_TCK);
  delta(prev, now, 1);
  require(now[1].cpu == 100);
  Detector d;
  for (int i = 0; i < 10; i++)
    require(!d.update(10).alert);
  require(d.update(98).alert);
  cout << "C++ OK\n";
}
