#include "project.hpp"
#include <chrono>
#include <poll.h>
#include <thread>
#include <unistd.h>
namespace et {

void demoWorker() {
  using namespace chrono;
  auto begin = steady_clock::now(), last = begin;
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
    if (steady_clock::now() - last >= milliseconds(950)) {
      cout << blocks << " " << x << endl;
      blocks = 0;
      last = steady_clock::now();
    }
  }
}
} // namespace et
