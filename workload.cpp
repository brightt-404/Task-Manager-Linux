#include "metrics.hpp"
namespace et {
void workload() {
  double load, up;
  string kernel;
  if (ifstream("/proc/loadavg") >> load && ifstream("/proc/uptime") >> up &&
      ifstream("/proc/sys/kernel/osrelease") >> kernel)
    cout << "L\t" << load << "\t" << up << "\t" << clean(kernel) << "\n";
}
} // namespace et
