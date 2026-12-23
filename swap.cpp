#include "metrics.hpp"
namespace et {
Counters swapping() {
  ifstream f("/proc/vmstat");
  Counters c;
  string s;
  long long k;
  while (f >> s >> k)
    if (s == "pswpin" || s == "pswpout" || s == "pgmajfault" || s == "pgfault")
      c[s] = {k};
  return c;
}
void printSwap(const Counters &a, const Counters &b, double t) {
  for (auto &[n, v] : b)
    if (a.count(n))
      cout << "V\t" << n << "\t" << max(0LL, v[0] - a.at(n)[0]) / t << "\n";
}
} // namespace et
