#include "metrics.hpp"
namespace et {
Counters disks() {
  ifstream f("/proc/diskstats");
  string s, n;
  Counters out;
  while (getline(f, s)) {
    istringstream in(s);
    int major, minor;
    Counts v(11);
    in >> major >> minor >> n;
    for (auto &x : v)
      in >> x;
    if (!in || n.find('/') != string::npos || n.rfind("loop", 0) == 0 ||
        n.rfind("ram", 0) == 0 || n.rfind("dm-", 0) == 0 ||
        n.rfind("md", 0) == 0)
      continue;
    error_code err;
    
    bool whole = (n.rfind("sd", 0) == 0 || n.rfind("vd", 0) == 0 ||
                  n.rfind("xvd", 0) == 0) &&
                 isalpha(static_cast<unsigned char>(n.back()));
    whole |= n.rfind("nvme", 0) == 0 && n.find('p') == string::npos;
    if (fs::exists("/sys/block", err) ? !fs::exists("/sys/block/" + n, err)
                                      : !whole)
      continue;
    out[n] = v;
  }
  return out;
}
void printDisk(const Counters &a, const Counters &b, double t) {
  for (auto &[name, v] : b)
    if (a.count(name)) {
      auto d = [&](int i) { return max(0LL, v[i] - a.at(name)[i]); };
      auto ops = d(0) + d(4);
      cout << "D\t" << clean(name) << "\t" << d(2) / 2048. / t << "\t"
           << d(6) / 2048. / t << "\t" << min(100., d(9) / 10. / t) << "\t"
           << ops / t << "\t" << (ops ? double(d(3) + d(7)) / ops : 0.) << "\n";
    }
}
} // namespace et
