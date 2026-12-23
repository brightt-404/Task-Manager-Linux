#include "metrics.hpp"
namespace et {
void memory() {
  ifstream f("/proc/meminfo");
  map<string, long long> data;
  string s, k;
  long long v;
  while (getline(f, s)) {
    istringstream in(s);
    if (in >> k >> v)
      data[k] = v;
  }
  if (data.count("MemAvailable:") && data["MemTotal:"] > 0)
    cout << "M\t" << data["MemTotal:"] / 1024. << "\t"
         << data["MemAvailable:"] / 1024. << "\t" << data["SwapTotal:"] / 1024.
         << "\t" << data["SwapFree:"] / 1024. << "\n";
}
} // namespace et
