#include "project.hpp"
#include <chrono>
#include <climits>
#include <filesystem>
#include <thread>
#include <unistd.h>
namespace et {
// Regression y = a*t + b over elapsed seconds, returning a and R².
pair<double, double> fit(const vector<double> &t, const vector<double> &y) {
  require(t.size() == y.size() && t.size() >= 2);
  double mt = accumulate(t.begin(), t.end(), 0.) / t.size(),
         my = accumulate(y.begin(), y.end(), 0.) / y.size(), xx = 0, xy = 0,
         yy = 0;
  for (size_t i = 0; i < t.size(); i++) {
    double a = t[i] - mt, b = y[i] - my;
    xx += a * a;
    xy += a * b;
    yy += b * b;
  }
  require(xx > 0);
  return {xy / xx, yy > 0 ? xy * xy / (xx * yy) : 0};
}
static string birth(string dir) {
  ifstream f(dir + "/stat");
  string s;
  if (!getline(f, s) || s.rfind(')') == string::npos)
    return "";
  istringstream in(s.substr(s.rfind(')') + 1));
  for (int j = 3; j <= 22; j++)
    if (!(in >> s))
      return "";
  return s;
}
void trend() {
  int pid = number("PID", getpid(), 1, INT_MAX),
      n = number("Number of one-second samples", 15, 3, 300);
  string dir = "/proc/" + to_string(pid), id = birth(dir);
  if (id.empty())
    throw runtime_error("Cannot read PID");
  namespace fs = std::filesystem;
  using namespace chrono;
  auto start = steady_clock::now();
  vector<double> t, rss, fd;
  for (int i = 0; i < n; i++) {
    this_thread::sleep_until(start + seconds(i));
    double kib = -1;
    ifstream f(dir + "/status");
    string s;
    while (getline(f, s))
      if (s.rfind("VmRSS:", 0) == 0)
        istringstream(s.substr(6)) >> kib;
    error_code ec;
    int count = 0;
    for (fs::directory_iterator it(dir + "/fd", ec), end; it != end && !ec;
         it.increment(ec))
      count++;
    if (birth(dir) != id) {
      cout << "Process ended or PID reused. Stopping.\n";
      break;
    }
    if (kib < 0)
      throw runtime_error("VmRSS unavailable");
    t.push_back(duration<double>(steady_clock::now() - start).count());
    rss.push_back(kib / 1024);
    if (!ec)
      fd.push_back(count);
    cout << i + 1 << "  RSS " << rss.back() << " MiB  FD "
         << (ec ? "N/A" : to_string(count)) << endl;
  }
  if (t.size() < 3)
    return;
  auto report = [&](string label, vector<double> &values, double threshold) {
    auto [s, r2] = fit(t, values);
    cout << label << "  " << s << "/s  R² " << r2;
    if (t.size() >= 8 && s >= threshold && r2 >= .85)
      cout << "  Sustained growth. Recheck after load falls before diagnosing "
              "a memory leak.";
    cout << "\n";
  };
  report("RSS MiB", rss, 1.);
  if (fd.size() == t.size())
    report("FD", fd, .5);
}
} // namespace et
