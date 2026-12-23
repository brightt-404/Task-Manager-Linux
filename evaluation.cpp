#include "linux_api.hpp"

#include "proc.hpp"
namespace et {
void replay() {
  ifstream f("session.csv");
  string s;
  if (!getline(f, s))
    throw runtime_error("Start monitoring first.");
  cout << s << "\n";
  vector<double> cpu, ram;
  while (getline(f, s)) {
    cout << s << "\n";
    replace(s.begin(), s.end(), ',', ' ');
    istringstream in(s);
    double i, x, y;
    if (in >> i >> x >> y) {
      cpu.push_back(x);
      ram.push_back(y);
    }
  }
  if (cpu.size() < 2)
    return;
  int k = number("Last sample in the first comparison period", cpu.size() / 2, 1,
                 cpu.size() - 1);
  auto report = [&](string label, vector<double> &v) {
    double a = accumulate(v.begin(), v.begin() + k, 0.) / k,
           b = accumulate(v.begin() + k, v.end(), 0.) / (v.size() - k);
    cout << label << " mean " << a << "% → " << b << "%, difference " << b - a
         << " percentage points\n";
  };
  report("CPU", cpu);
  report("RAM", ram);
}

} // namespace et
