#include "metrics.hpp"
#include <poll.h>
#include <unistd.h>
namespace et {
void watch(bool once) {
  auto prev = collect();
  auto c = cores(), d = disks(), n = interfaces(), v = swapping();
  auto t = Clock::now();
  int period = 1000;
  bool control = !once;
  do {
    // The dashboard sends one byte per change. Recompute the next
    // deadline relative to the previous sample, keeping the counters.
    while (true) {
      auto due = t + chrono::milliseconds(period);
      if (!control || Clock::now() >= due) {
        this_thread::sleep_until(due);
        break;
      }
      pollfd fd{STDIN_FILENO, POLLIN, 0};
      int ms = chrono::ceil<chrono::milliseconds>(due - Clock::now()).count();
      int ready = poll(&fd, 1, max(0, ms));
      if (!ready || (ready < 0 && errno == EINTR)) continue;
      char ch;
      if (ready < 0 || read(STDIN_FILENO, &ch, 1) != 1) control = false;
      else if (ch == '1' || ch == '2' || ch == '4') period = (ch - '0') * 500;
    }
    auto started = Clock::now();
    auto now = collect();
    auto next = Clock::now();
    double secs = chrono::duration<double>(next - t).count();
    auto cc = cores(), dd = disks(), nn = interfaces(), vv = swapping();
    delta(prev, now, secs);
    cout << "BEGIN\nINTERVAL\t" << period << "\t" << secs * 1000 << "\n";
    printCores(c, cc);
    printDisk(d, dd, secs);
    printNet(n, nn, secs);
    printSwap(v, vv, secs);
    memory();
    workload();
    volumes();
    pressure();
    processes(prev, now, secs);

    cout << "TIMING\t"
         << chrono::duration_cast<chrono::nanoseconds>(next.time_since_epoch()).count()
         << "\t" << chrono::duration<double, milli>(Clock::now() - started).count() << "\n";
    cout << "END" << endl;
    t = next;
    prev.swap(now);
    c.swap(cc);
    d.swap(dd);
    n.swap(nn);
    v.swap(vv);
  } while (!once && cout);
}
} // namespace et
