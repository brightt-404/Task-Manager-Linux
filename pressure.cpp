#include "metrics.hpp"
namespace et {
void pressure() {
  for (string k : {"cpu", "memory", "io"}) {
    ifstream f("/proc/pressure/" + k);
    string s;
    while (getline(f, s))
      if (s.rfind("some avg10=", 0) == 0) {
        double x;
        if (istringstream(s.substr(11)) >> x)
          cout << "S\t" << k << "\t" << x << "\n";
      }
  }
}
} // namespace et
