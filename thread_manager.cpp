#include "linux_api.hpp"

#include "proc.hpp"
namespace et {
void threads() {
  int p = number("PID", getpid(), 1, INT_MAX);
  auto t = sample("/proc/" + to_string(p) + "/task");
  require(!t.empty());
  double total = 0, sq = 0;
  for (auto &[id, x] : t) {
    cout << "TID " << id << "  " << x.name << "  " << x.cpu << "%\n";
    string dir = "/proc/" + to_string(p) + "/task/" + to_string(id);
    ifstream st(dir + "/status");
    string line;
    while (getline(st, line))
      if (line.find("ctxt_switches:") != string::npos)
        cout << "  " << line << "\n";
    ifstream stat(dir + "/stat");
    if (getline(stat, line) && line.rfind(')') != string::npos) {
      istringstream fields(line.substr(line.rfind(')') + 1));
      string val;
      for (int i = 3; i <= 39; i++)
        fields >> val;
      if (fields)
        cout << "  Last CPU " << val << "\n";
    }
    total += x.cpu;
    sq += x.cpu * x.cpu;
  }
  if (sq)
    cout << "Jain " << total * total / (t.size() * sq) << "\n";
}

} // namespace et
namespace et {}
