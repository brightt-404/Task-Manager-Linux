#include "proc.hpp"
#include <arpa/inet.h>
namespace et {
static string endpoint(string s) {
  auto pos = s.find(':');
  if (pos != 8)
    return s;
  in_addr ip{};
  ip.s_addr = stoul(s.substr(0, pos), nullptr, 16);
  return string(inet_ntoa(ip)) + ":" +
         to_string(stoul(s.substr(pos + 1), nullptr, 16));
}
static map<string, pair<double, double>> traffic() {
  map<string, pair<double, double>> v;
  ifstream f("/proc/net/dev");
  string s;
  while (getline(f, s)) {
    auto p = s.find(':');
    if (p == string::npos)
      continue;
    istringstream in(s.substr(p + 1));
    double x = 0, y = 0;
    in >> x;
    for (int i = 0; i < 8; i++)
      in >> y;
    if (in)
      v[s.substr(0, p)] = {x, y};
  }
  return v;
}
void network() {
  auto a = traffic();
  this_thread::sleep_for(chrono::seconds(1));
  for (auto &[name, p] : traffic())
    if (a.count(name))
      cout << name << " ↓ " << (p.first - a[name].first) / 1024 << " ↑ "
           << (p.second - a[name].second) / 1024 << " KiB/s\n";
  map<string, set<int>> owners;
  for (auto &[pid, p] : collect()) {
    error_code e;
    for (fs::directory_iterator it("/proc/" + to_string(pid) + "/fd", e), end;
         !e && it != end; it.increment(e)) {
      error_code err;
      auto s = fs::read_symlink(it->path(), err).string();
      if (s.rfind("socket:[", 0) == 0)
        owners[s.substr(8, s.size() - 9)].insert(pid);
    }
  }
  for (string proto : {"tcp", "udp"}) {
    ifstream f("/proc/net/" + proto);
    string line;
    getline(f, line);
    while (getline(f, line)) {
      istringstream in(line);
      string skip, l, r, st, ino;
      if (in >> skip >> l >> r >> st >> skip >> skip >> skip >> skip >> skip >>
          ino) {
        cout << proto << " " << endpoint(l) << " ↔ " << endpoint(r)
             << " state(hex) " << st << " PID ";
        if (owners[ino].empty())
          cout << "?";
        show(owners[ino]);
      }
    }
  }
}
} // namespace et
