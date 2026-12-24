#include "project.hpp"
#include <chrono>
#include <poll.h>
#include <thread>
#include <unistd.h>
namespace et {

void demoWorker() {
  using namespace chrono;
  auto begin = steady_clock::now();
  int duty = 82;
  unsigned long long x = 17, blocks = 0;
  while (steady_clock::now() - begin < seconds(90)) {
    auto t = steady_clock::now();
    pollfd pipe{STDIN_FILENO, POLLIN, 0};
    if (poll(&pipe, 1, 0) > 0) {
      char c = 0;
      if (read(0, &c, 1) != 1 || c != 'L')
        return;
      duty = 20;
    }
    while (steady_clock::now() - t < milliseconds(duty)) {
      for (int i = 0; i < 10000; i++)
        x = x * 6364136223846793005ULL + 1;
      blocks++;
    }
    this_thread::sleep_until(t + milliseconds(100));
    // Monotonic timestamps and cumulative work survive different UI cadences.
    auto ns = duration_cast<nanoseconds>(steady_clock::now().time_since_epoch());
    cout << ns.count() << " " << blocks << " " << x << endl;
  }
}
} // namespace et
