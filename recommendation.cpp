#include "project.hpp"
namespace et {
double pearson(vector<double> x, vector<double> y) {
  require(x.size() == y.size() && !x.empty());
  double mx = accumulate(x.begin(), x.end(), 0.) / x.size(),
         my = accumulate(y.begin(), y.end(), 0.) / y.size(), a = 0, b = 0,
         c = 0;
  for (size_t i = 0; i < x.size(); i++) {
    double u = x[i] - mx, v = y[i] - my;
    a += u * v;
    b += u * u;
    c += v * v;
  }
  return b * c > 0 ? a / sqrt(b * c) : 0;
}
static double median(vector<double> v) {
  sort(v.begin(), v.end());
  return (v[v.size() / 2] + v[(v.size() - 1) / 2]) / 2;
}
void advice() {
  ifstream f("session.csv");
  string line;
  getline(f, line);
  vector<double> x, y;
  map<pair<int, long long>, vector<pair<double, double>>> groups;
  bool on = false;
  int peaks = 0;
  double high = 0;
  while (getline(f, line)) {
    replace(line.begin(), line.end(), ',', ' ');
    istringstream row(line);
    int i, p, ca, ma;
    long long start = 0;
    double cpu, ram, e, z, c, u, slope = 0;
    if (!(row >> i >> cpu >> ram >> e >> z >> c >> p >> u >> ca >> ma))
      continue;
    row >> start >> slope;
    x.push_back(cpu);
    y.push_back(ram);
    if (p)
      groups[{p, start}].push_back({cpu, u});
    auto norm = [](double a) { return clamp(a, 0., 1.); };
    double score = 25 * norm(cpu / 90) + 20 * norm(e / 90) + 20 * norm(z / 4) +
                   20 * norm(c / 8) + 15 * norm(slope / 2);
    if (!on && score >= 70) {
      on = true;
      peaks++;
    } else if (on && score < 50)
      on = false;
    high = max(high, score);
  }
  if (x.empty())
    throw runtime_error("Record a monitoring session first.");
  double mid = median(x);
  auto dev = x;
  for (auto &v : dev)
    v = abs(v - mid);
  double mad = median(dev);
  cout << "Peak CPU score " << high << "/100  high periods " << peaks
       << "  Pearson CPU/RAM " << pearson(x, y) << "  Last modified Z ";
  if (mad > 0)
    cout << .67449 * (x.back() - mid) / mad;
  else
    cout << "N/A";
  cout << "\n";
  vector<tuple<double, int, long long, int>> ranked;
  for (auto &[id, vals] : groups) {
    vector<double> a, b;
    for (auto [cpu, u] : vals) {
      a.push_back(cpu);
      b.push_back(u);
    }
    double avg = accumulate(b.begin(), b.end(), 0.) / b.size();
    double score = 40 * min(1., avg / 100) +
                   20 * clamp((b.back() - b.front()) / 100, 0., 1.) +
                   20. * b.size() / x.size() + 20 * max(0., pearson(a, b));
    ranked.emplace_back(score, id.first, id.second, b.size());
  }
  sort(ranked.rbegin(), ranked.rend());
  cout
      << "Candidates among top CPU samples (not proof of causation)\n";
  for (int i = 0; i < min(5, int(ranked.size())); i++) {
    auto [score, p, start, n] = ranked[i];
    cout << "PID " << p << " start " << start << "  score " << score
         << "  samples " << n << "\n";
  }
  if (high >= 70 || *max_element(x.begin(), x.end()) >= 90)
    cout << "High CPU. Review PSI and busy threads. Consider nice "
            "adjustments via option → 25 under contention.\n";
  if (*max_element(y.begin(), y.end()) >= 85)
    cout << "High memory usage. Check swap and RSS trends.\n";
  cout << "Compare periods and completed work with --replay.\n";
}
} // namespace et
