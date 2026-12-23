#include "linux_api.hpp"
const ProcessInfo *findProcessByPid(const vector<ProcessInfo> &processes,
                                    int pid) {
  for (const auto &p : processes) {
    if (p.pid == pid) {
      return &p;
    }
  }

  return nullptr;
}

const ProcessInfo *findProcessByPidText(const vector<ProcessInfo> &processes,
                                        const string &pidText) {
  for (const auto &p : processes) {
    if (to_string(p.pid) == pidText) {
      return &p;
    }
  }

  return nullptr;
}

void printSubtreeRecursive(const vector<ProcessInfo> &processes, int pid,
                           int level) {
  const ProcessInfo *current = findProcessByPid(processes, pid);

  if (current == nullptr) {
    return;
  }

  cout << string(level * 4, ' ');

  if (level > 0) {
    cout << "|-- ";
  }

  cout << current->name << " (PID: " << current->pid
       << ", PPID: " << current->ppid << ")" << endl;

  vector<const ProcessInfo *> children;

  for (const auto &p : processes) {
    if (p.ppid == pid && p.pid != pid) {
      children.push_back(&p);
    }
  }

  sort(children.begin(), children.end(),
       [](const ProcessInfo *a, const ProcessInfo *b) {
         return a->pid < b->pid;
       });

  for (const auto *child : children) {
    printSubtreeRecursive(processes, child->pid, level + 1);
  }
}

void printFullProcessTree(const vector<ProcessInfo> &processes) {
  vector<const ProcessInfo *> roots;

  for (const auto &p : processes) {
    if (p.ppid == 0 || findProcessByPid(processes, p.ppid) == nullptr) {
      roots.push_back(&p);
    }
  }

  sort(roots.begin(), roots.end(),
       [](const ProcessInfo *a, const ProcessInfo *b) {
         return a->pid < b->pid;
       });

  cout << "\n========== FULL PROCESS TREE ==========" << endl;

  for (const auto *root : roots) {
    printSubtreeRecursive(processes, root->pid, 0);

    cout << endl;
  }
}

void printParentChain(const vector<ProcessInfo> &processes, int pid) {
  vector<const ProcessInfo *> chain;

  const ProcessInfo *current = findProcessByPid(processes, pid);

  int safetyCount = 0;

  while (current != nullptr &&
         safetyCount <= static_cast<int>(processes.size())) {
    chain.push_back(current);

    if (current->ppid == 0 || current->ppid == current->pid) {
      break;
    }

    current = findProcessByPid(processes, current->ppid);

    safetyCount++;
  }

  reverse(chain.begin(), chain.end());

  cout << "\n========== PARENT CHAIN ==========" << endl;

  for (size_t i = 0; i < chain.size(); i++) {
    cout << string(i * 4, ' ');

    if (i > 0) {
      cout << "`-- ";
    }

    cout << chain[i]->name << " (PID: " << chain[i]->pid
         << ", PPID: " << chain[i]->ppid << ")" << endl;
  }
}

void printDirectChildren(const vector<ProcessInfo> &processes, int parentPid) {
  vector<ProcessInfo> children;

  for (const auto &p : processes) {
    if (p.ppid == parentPid) {
      children.push_back(p);
    }
  }

  sort(
      children.begin(), children.end(),
      [](const ProcessInfo &a, const ProcessInfo &b) { return a.pid < b.pid; });

  if (children.empty()) {
    cout << "This process has no direct children." << endl;

    cout << "Total direct children: 0" << endl;

    return;
  }

  printProcessHeader();

  for (const auto &child : children) {
    printProcess(child);
  }

  cout << "Total direct children: " << children.size() << endl;
}
// ======================================================
// V7: REALTIME SYSTEM MONITOR
// ======================================================

#include "proc.hpp"
namespace et {
void tree() {
  auto t = sample();
  map<int, Row> children;
  set<int> visited;
  for (auto &[i, p] : t)
    children[p.ppid].push_back(i);
  
  Row order, stack;
  map<int, int> depth;
  map<int, double> totals, pss;
  map<int, int> missing;
  for (auto &[pid, info] : t) {
    ifstream f("/proc/" + to_string(pid) + "/smaps_rollup");
    string line;
    missing[pid] = 1;
    while (getline(f, line))
      if (line.rfind("Pss:", 0) == 0) {
        double k;
        if (istringstream(line.substr(4)) >> k) {
          pss[pid] = k / 1024;
          missing[pid] = 0;
        }
        break;
      }
  }
  for (auto &[i, p] : t)
    if (!t.count(p.ppid))
      stack.push_back(i);
  for (auto &[id, p] : t) {
    if (stack.empty() && !visited.count(id))
      stack.push_back(id);
    while (!stack.empty()) {
      int i = stack.back();
      stack.pop_back();
      if (!visited.insert(i).second)
        continue;
      order.push_back(i);
      totals[i] = t.at(i).cpu;
      for (int j : children[i])
        if (!visited.count(j)) {
          depth[j] = depth[i] + 1;
          stack.push_back(j);
        }
    }
  }
  for (auto it = order.rbegin(); it != order.rend(); it++) {
    int parent = t.at(*it).ppid;
    pss[parent] += pss[*it];
    missing[parent] += missing[*it];
    totals[t.at(*it).ppid] += totals[*it];
  }
  cout << "Self CPU   Tree CPU   Tree PSS MiB   PID / Name (* incomplete)\n";
  for (int i : order)
    cout << left << setw(12) << t.at(i).cpu << setw(10) << totals[i] << setw(10)
         << pss[i] << (missing[i] ? "*   " : "    ")
         << string(2 * min(40, depth[i]), ' ') << i << " " << t.at(i).name
         << "\n";
}

} // namespace et
