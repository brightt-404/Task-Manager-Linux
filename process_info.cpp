#include "metrics.hpp"
namespace et {
string clean(string s) {
  for (char &c : s)
    if ((unsigned char)c < 32 || c == 127)
      c = ' ';
  return s;
}
Info status(int pid) {
  Info a;
  ifstream f("/proc/" + to_string(pid) + "/status");
  string s, k;
  while (getline(f, s)) {
    istringstream in(s);
    in >> k;
    if (k == "Uid:")
      in >> a.uid;
    else if (k == "VmRSS:")
      in >> a.rss;
    else if (k == "Threads:")
      in >> a.threads;
    else if (k == "State:")
      in >> a.state;
  }
  return a;
}
} // namespace et
