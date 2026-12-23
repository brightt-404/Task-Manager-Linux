#include "metrics.hpp"
namespace et {

void trends(const map<Id, long long> &rss) {
  static map<Id, deque<pair<double, double>>> history;
  set<Id> alive;
  for (auto &[key, value] : rss) {
    alive.insert(key);
    auto &v = history[key];
    auto id = key.first;
    v.push_back(
        {chrono::duration<double>(Clock::now().time_since_epoch()).count(),
         value / 1024.});
    if (v.size() > 30)
      v.pop_front();
    if (v.size() >= 10) {
      vector<double> x, y;
      for (auto [t, r] : v) {
        x.push_back(t - v.front().first);
        y.push_back(r);
      }
      auto [rate, r2] = fit(x, y);
      if (rate >= 1.0 && r2 >= .85)
        cout << "T\t" << id << "-" << key.second << "\t" << rate << "\t" << r2
             << "\n";
    }
  }
  for (auto it = history.begin(); it != history.end();)
    if (!alive.count(it->first))
      it = history.erase(it);
    else
      ++it;
}
} // namespace et
