#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <deque>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <map>
#include <numeric>
#include <set>
#include <sstream>
#include <stdexcept>
#include <tuple>
#include <vector>
namespace et {
using namespace std;
using Row = vector<int>;
using Matrix = vector<Row>;
inline void require(bool ok) {
  if (!ok)
    throw invalid_argument(
        "Check the column count, ranges and input values.");
}
inline Row numbers(string line) {
  replace(line.begin(), line.end(), ',', ' ');
  istringstream in(line);
  Row a;
  string s;
  while (in >> s) {
    size_t k;
    int x = stoi(s, &k);
    require(k == s.size() && x >= 0 && x <= 10000000 && a.size() < 1000);
    a.push_back(x);
  }
  require(!a.empty());
  return a;
}
inline string ask(string label, string def = "") {
  cout << label;
  if (!def.empty())
    cout << " [" << def << "]";
  cout << " > " << flush;
  string x;
  if (!getline(cin, x))
    throw runtime_error("Input closed.");
  return x.empty() ? def : x;
}
inline int number(string label, int d, int lo, int hi) {
  auto v = numbers(ask(label, to_string(d)));
  require(v.size() == 1 && v.front() >= lo && v.front() <= hi);
  return v.front();
}
template <class T> void show(const T &v) {
  for (auto &x : v)
    cout << x << " ";
  cout << "\n";
}
void demoWorker();
void watch(bool once);
void monitor(int);
void network();
void affinity();
void listCg();
void advice();
void incident();
double pearson(vector<double>, vector<double>);
void trend();
pair<double, double> fit(const vector<double> &, const vector<double> &);
void tree();
void threads();
void replay();
void control(int);
void ipc();
struct Analysis {
  double ewma, z, cusum, slope;
  bool alert;
};
class Detector {
  deque<double> history;
  double smooth = 0, sum = 0;

public:
  Analysis update(double);
};
} // namespace et
int classicMenu();
