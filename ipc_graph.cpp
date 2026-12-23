#include "proc.hpp"
namespace et {
// Group shared inodes without inferring lock dependencies.
void ipc() {
  map<string, map<int, string>> owners;
  map<int, set<int>> adjacency;
  for (auto &[pid, p] : collect()) {
    string root = "/proc/" + to_string(pid);
    error_code ec;
    for (fs::directory_iterator it(root + "/fd", ec), end; !ec && it != end;
         it.increment(ec)) {
      error_code err;
      auto name = fs::read_symlink(it->path(), err).string();
      if (name.rfind("pipe:[", 0) && name.rfind("socket:[", 0) &&
          name.rfind("/dev/shm/", 0))
        continue;
      ifstream f(root + "/fdinfo/" + it->path().filename().string());
      string line, mode = "?";
      while (getline(f, line))
        if (line.rfind("flags:", 0) == 0) {
          int flags = 0;
          if (istringstream(line.substr(6)) >> oct >> flags)
            mode = vector<string>{"R", "W", "RW", "?"}[flags & O_ACCMODE];
        }
      owners[name][pid] += mode;
    }
  }
  cout << "Pipes shared across PIDs and their descriptors (R read, W write)\n";
  for (auto &[name, group] : owners)
    if (group.size() > 1) {
      cout << name << "  ";
      int first = group.begin()->first;
      for (auto &[pid, mode] : group) {
        cout << pid << "(" << mode << ") ";
        adjacency[first].insert(pid);
        adjacency[pid].insert(first);
      }
      cout << "\n";
    }
  set<int> seen;
  for (auto &[pid, edges] : adjacency)
    if (seen.insert(pid).second) {
      deque<int> q{pid};
      Row component;
      while (!q.empty()) {
        int x = q.front();
        q.pop_front();
        component.push_back(x);
        for (int y : adjacency[x])
          if (seen.insert(y).second)
            q.push_back(y);
      }
      cout << "BFS component ";
      show(component);
    }
}
} // namespace et
