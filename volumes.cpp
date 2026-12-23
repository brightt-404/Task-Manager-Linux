#include "metrics.hpp"
#include <sys/statvfs.h>
namespace et {
void volumes() {
  struct statvfs st{};
  if (statvfs("/", &st) == 0 && st.f_blocks)
    cout << "F\t" << double(st.f_blocks) * st.f_frsize / (1ULL << 30) << "\t"
         << double(st.f_bavail) * st.f_frsize / (1ULL << 30) << "\n";
}
} // namespace et
