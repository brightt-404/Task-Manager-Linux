#include "project.hpp"
using namespace et;
int main(int argc, char **argv) {
  cout << fixed << setprecision(3);
  string mode = argc > 1 ? argv[1] : "";
  try {
    if (mode == "--stream" || mode == "--snapshot")
      watch(mode == "--snapshot");
    else if (mode == "--worker")
      demoWorker();
    else if (mode == "--tree")
      tree();
    else if (mode == "--network")
      network();
    else if (mode == "--threads")
      threads();
    else if (mode == "--trend")
      trend();
    else if (mode == "--ipc")
      ipc();
    else if (mode == "--affinity")
      affinity();
    else if (mode == "--cgroup")
      listCg();
    else if (mode == "--advice")
      advice();
    else if (mode == "--replay")
      replay();
    else if (mode == "--report")
      incident();
    else if (mode.empty() || mode == "--legacy")
      return classicMenu();
    else
      return 2;
  } catch (const exception &e) {
    cerr << e.what() << endl;
    return 1;
  }
}
