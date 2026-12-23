#include "metrics.hpp"
namespace et {
Counters interfaces() {
  ifstream f("/proc/net/dev");
  string s;
  Counters out;
  while (getline(f, s)) {
    auto k = s.find(':');
    if (k == string::npos)
      continue;
    istringstream in(s.substr(k + 1));
    Counts v(16);
    for (auto &x : v)
      in >> x;
    auto name = s.substr(0, k);
    name.erase(0, name.find_first_not_of(" "));
    if (in && name != "lo")
      out[clean(name)] = {v[0], v[8], v[2] + v[10], v[3] + v[11]};
  }
  return out;
}
void printNet(const Counters &a, const Counters &b, double t) {
  for (auto &[n, v] : b)
    if (a.count(n)) {
      auto d = [&](int i) { return max(0LL, v[i] - a.at(n)[i]); };
      cout << "N\t" << n << "\t" << d(0) / 1024. / t << "\t" << d(1) / 1024. / t
           << "\t" << d(2) << "\t" << d(3) << "\n";
    }
}
} // namespace et
