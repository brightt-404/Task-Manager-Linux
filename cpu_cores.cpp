#include "metrics.hpp"
namespace et {
Counters cores() {
  ifstream f("/proc/stat");
  string line, name;
  Counters out;
  while (getline(f, line) && line.rfind("cpu", 0) == 0) {
    istringstream in(line);
    in >> name;
    Counts fields(8,0);
    long long sum = 0, idle = 0, x;
    for (int i = 0; i < 8 && in >> x; i++) {
      fields[i]=x;
      sum += x;
      if (i == 3 || i == 4)
        idle += x;
    }
    out[name] = {sum, idle, fields[0]+fields[1], fields[2]+fields[5]+fields[6], fields[3], fields[4], fields[7]};
  }
  return out;
}
void printCores(const Counters &a, const Counters &b) {
  for (auto &[n, v] : b)
    if (a.count(n)) {
      auto d = v[0] - a.at(n)[0];
      if (d > 0 && n=="cpu" && v.size()>=7 && a.at(n).size()>=7) {
        cout << "TIMES";
        for(int i=2;i<7;i++) cout << "\t" << clamp(100.*(v[i]-a.at(n)[i])/d,0.,100.);
        cout << "\n";
      }
      if (d > 0)
        cout << "C\t" << n << "\t"
             << clamp(100. - 100. * (v[1] - a.at(n)[1]) / d, 0., 100.) << "\n";
    }
}
} // namespace et
