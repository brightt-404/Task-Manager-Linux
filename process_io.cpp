#include "metrics.hpp"
namespace et {
Counts procIO(int pid) {
  ifstream f("/proc/" + to_string(pid) + "/io");
  string k;
  long long v;
  Counts r(2, -1);
  while (f >> k >> v) {
    if (k == "read_bytes:")
      r[0] = v;
    if (k == "write_bytes:")
      r[1] = v;
  }
  return r;
}
void processes(const Table &old, const Table &now, double t) {
  static map<Id, Counts> before;
  map<Id, Counts> after;
  map<Id, long long> rss;
  for (auto &[id, p] : now) {
    auto a = status(id);
    if (a.uid < 0)
      continue;
    Id key{id, p.start};
    auto bytes = procIO(id);
    after[key] = bytes;
    if (readStat("/proc/" + to_string(id)).start != p.start)
      continue;
    if (a.rss >= 0)
      rss[key] = a.rss;
    bool known = old.count(id) && old.at(id).start == p.start;
    cout << "P\t" << id << "\t" << p.ppid << "\t" << (known ? p.cpu : -1)
         << "\t" << (a.rss < 0 ? -1 : a.rss / 1024.) << "\t" << a.threads
         << "\t" << a.state << "\t" << p.start << "\t" << clean(p.name) << "\t"
         << a.uid;
    for (int j = 0; j < 2; j++)
      cout << "\t"
           << (before.count(key) && before[key][j] >= 0 &&
                       bytes[j] >= before[key][j]
                   ? (bytes[j] - before[key][j]) / 1024. / t
                   : -1);
    cout << "\n";
  }
  trends(rss);
  before.swap(after);
}
} // namespace et
