# BÁO CÁO ĐỒ ÁN MÔN HỌC
## Đề tài: ET4291 Linux Task Manager — Hệ thống giám sát và phân tích tài nguyên tiến trình trên Linux

| Thông tin | Nội dung |
|---|---|
| **Học phần** | Hệ điều hành (ET4291) |
| **Môi trường mục tiêu** | Ubuntu Linux / Ubuntu trên WSL |
| **Ngôn ngữ & công nghệ** | C++17 (stdlib, POSIX), Python 3.9+ (stdlib), HTML5 / CSS3 / JavaScript thuần |
| **Mã nguồn** | Repository `Task-Manager-Linux` (52 tệp mã nguồn & tài liệu, ~10.8K dòng) |
| **Sinh viên thực hiện** | *(Điền họ tên — MSSV)* |
| **Lớp / Giảng viên hướng dẫn** | *(Điền thông tin)* |

---

## Tóm tắt

**ET4291 Linux Task Manager** là ứng dụng giám sát tiến trình và tài nguyên cục bộ dành cho hệ điều hành Linux (Ubuntu và Ubuntu trên WSL). Dự án được thiết kế theo kiến trúc **3 tầng tách biệt**:

1. **Tầng thu thập (C++17):** Đọc trực tiếp các bộ đếm của kernel Linux từ `/proc`, `/sys` và `statvfs`, tính toán độ biến thiên (*delta*) theo thời gian thực tế (`steady_clock`) và phát luồng bản ghi dạng văn bản (`BEGIN ... END`).
2. **Tầng phân tích & máy chủ cục bộ (Python 3):** Tiêu thụ dữ liệu qua mô hình **Producer–Consumer** với hàng đợi hữu hạn 4 phần tử (`queue.Queue(maxsize=4)`), bảo vệ trạng thái chia sẻ bằng `threading.RLock`, áp dụng các thuật toán phân tích (EMA, hysteresis 3/5 giây, top-5 min-heap, hồi quy tuyến tính RSS, đồ thị chờ *wait-for graph* phát hiện chu trình deadlock) và phục vụ giao diện web chỉ trên loopback `127.0.0.1`.
3. **Tầng trình bày (Web thuần):** Giao diện dashboard 12 tab chạy trên trình duyệt hiện đại mà không cần thư viện ngoài, hỗ trợ trực quan hóa số liệu, theo dõi theo PID, thử nghiệm có kiểm soát (Before/After), phát hiện IPC/khóa tệp và lưu/phát lại phiên làm việc.

---

## Chương 1. Đặt vấn đề, mục tiêu và phạm vi

### 1.1. Đặt vấn đề
Khi một hệ thống Linux hoạt động chậm lại, người dùng thường khó trả lời nhanh ba câu hỏi cốt lõi:
- **Tài nguyên nào đang chịu áp lực?** (CPU, bộ nhớ RAM/Swap, ổ đĩa I/O hay mạng?)
- **Tiến trình nào là ứng viên liên quan?** (Tiêu tốn nhiều CPU, tăng RSS kéo dài, có trạng thái bất thường hay đang tranh chấp khóa tệp?)
- **Hành động can thiệp có mang lại thay đổi thực sự không?** (Sau khi ghim CPU, tăng `nice`, giảm tải hoặc tạm dừng tiến trình thì các chỉ số biến đổi ra sao?)

Các công cụ dòng lệnh rời rạc (`top`, `ps`, `iostat`, `lsof`) mạnh nhưng phân mảnh, đòi hỏi tổng hợp thủ công và khó trực quan hóa so sánh Trước/Sau trên cùng một trục thời gian.

### 1.2. Mục tiêu đề tài
- Xây dựng công cụ giám sát toàn diện tài nguyên hệ thống và tiến trình theo thời gian thực trên Linux.
- Ứng dụng trực tiếp các kiến thức cốt lõi của môn Hệ điều hành: tiến trình & cây tiến trình, luồng (TID), lập lịch CPU (`affinity`, `nice`), đồng bộ hóa (`RLock`, Producer–Consumer), deadlock (*wait-for graph*), bộ nhớ ảo (`VmRSS`, `VmPTE`, *page fault*), và I/O thiết bị khối.
- Đảm bảo an toàn khi can thiệp tiến trình (chống lỗi tái sử dụng PID, giới hạn quyền người dùng thường, sử dụng `pidfd`) và bảo mật giao diện web cục bộ.
- Cung cấp kịch bản thí nghiệm an toàn thông qua tiến trình giả lập `demoWorker` để đo đạc Trước/Sau mà không ảnh hưởng tới ứng dụng thật.

### 1.3. Phạm vi và giới hạn môi trường
- Hoạt động ở chế độ người dùng thường (*non-root*) trên Ubuntu hoặc Ubuntu WSL.
- Trên WSL, các bộ đếm phản ánh môi trường Linux ảo hóa, không phải toàn bộ máy chủ Windows.
- Một số cảm biến phần cứng (nhiệt độ, GPU, `powercap/energy_uj`), dữ liệu áp lực (`/proc/pressure/*`) hoặc dịch vụ `systemd` có thể không khả dụng tùy cấu hình kernel/ảo hóa; khi đó hệ thống hiển thị dấu `—` thay vì giả lập số liệu.
- Song song với web dashboard, tệp thực thi C++ còn giữ chế độ giao diện terminal cổ điển (`make run` → `classicMenu()`), tách biệt dữ liệu với dashboard web.

---

## Chương 2. Kiến trúc tổng thể và luồng dữ liệu

### 2.1. Sơ đồ luồng dữ liệu

```mermaid
flowchart TD
    A["Linux Kernel counters (/proc, /sys, statvfs)"] --> B["C++17 Sampler (taskmanager --stream)"]
    B -->|"pipe stdout (BEGIN ... END)"| C["Reader thread: collect()"]
    G["Web Dashboard (127.0.0.1 + token URL)"] -->|"POST /action (đổi chu kỳ '1'/'2'/'4')"| B
    C --> D["Bounded Queue (maxsize = 4)"]
    D --> E["Consumer thread: consume() dưới RLock"]
    E --> F["History deque (600 mẫu) · Events (100) · Health alerts"]
    F --> G
    G --> H{"Người dùng xác nhận thao tác?"}
    H -->|"Có"| I["Kiểm tra danh tính PID-starttime & quyền sở hữu"]
    I --> J["pidfd_send_signal / affinity / nice / demoWorker"]
    J --> K["So sánh 5 mẫu Trước vs 5 mẫu Sau (bỏ 2 mẫu chuyển tiếp)"]
    E --> K
    K --> G
```

### 2.2. Thiết kế giao thức IPC giữa C++ và Python
- Tiến trình Python khởi chạy `./taskmanager --stream` làm tiến trình con (`subprocess.Popen`) với hai đường ống `stdin` và `stdout`.
- **Chiều dữ liệu (C++ → Python):** Mỗi lần lấy mẫu là một khối bắt đầu bằng dòng `BEGIN`, kết thúc bằng `END`. Các bản ghi bên trong phân tách bằng ký tự `\t` theo tiền tố:
  - `INTERVAL`: chu kỳ đặt (`period_ms`) và thời gian đo thực tế (`elapsed_ms`).
  - `TIMES`, `C`: phân loại thời gian CPU (`usr`, `sys`, `idle`, `wait`, `steal`) và mức sử dụng tổng/`per-core`.
  - `M`, `V`: dung lượng bộ nhớ/swap và tốc độ `pswpin`, `pswpout`, `pgfault`, `pgmajfault`.
  - `D`, `F`, `N`: chỉ số ổ đĩa khối, dung lượng phân vùng gốc `/`, và lưu lượng mạng (loại bỏ `lo`).
  - `L`, `S`: load average, uptime, phiên bản kernel và áp lực PSI (`some avg10`).
  - `T`: cảnh báo tăng RSS liên tục từ hồi quy tuyến tính.
  - `P`: danh sách tiến trình (`pid, ppid, cpu, rss, threads, state, start, name, uid, read, write`).
- **Chiều điều khiển (Python → C++):** Giao diện hỗ trợ ba chu kỳ lấy mẫu **0.5s (2 Hz)**, **1s (1 Hz, mặc định)**, **2s (0.5 Hz)**. Khi đổi chu kỳ, Python ghi duy nhất một byte (`'1'`, `'2'`, `'4'`) vào `stdin`. Phía C++ dùng `poll()` trên `STDIN_FILENO` để nhận lệnh ngay trong lúc ngủ, tính lại hạn `due` từ mốc mẫu trước mà **không reset bộ đếm**.

---

## Chương 3. Thiết kế chi tiết các module

### 3.1. Tầng C++17 (Thu thập và xử lý số liệu thô)

| Tệp mã nguồn | Vai trò chính |
|---|---|
| `main.cpp` | Điều phối chế độ chạy (`--stream`, `--snapshot`, `--worker`, `--legacy` và các lệnh phụ). |
| `sampler.cpp` | Vòng lặp lấy mẫu chính `watch()`, dùng `steady_clock` và `poll()` điều khiển chu kỳ động. |
| `cpu_cores.cpp` | Đọc `/proc/stat`, tính CPU tổng, theo từng nhân và 5 nhóm thời gian CPU. |
| `storage.cpp` | Đọc `/proc/diskstats`, lọc thiết bị vật lý qua `/sys/block` (bỏ `loop`, `ram`, `dm-`, `md`). |
| `net_rates.cpp` | Đọc `/proc/net/dev`, bỏ qua `lo`, tính tốc độ RX/TX (KiB/s) và số lỗi/drop gói tin. |
| `memory.cpp`, `swap.cpp` | Đọc `/proc/meminfo` (`MemAvailable`) và tốc độ page fault/swap từ `/proc/vmstat`. |
| `workload.cpp`, `volumes.cpp`, `pressure.cpp` | Đọc `/proc/loadavg`, `/proc/uptime`, `statvfs("/")`, và PSI `/proc/pressure/{cpu,memory,io}`. |
| `trends.cpp` | Lưu tối đa 30 mẫu RSS gần nhất theo `(PID, starttime)` và chạy hồi quy tuyến tính `fit(x, y)`. |
| `demo.cpp` | Tiến trình giả lập `demoWorker` chạy tối đa 90 giây (chu kỳ 100 ms: `duty = 82 ms`, giảm về `20 ms` khi nhận byte `'L'`). |
| `process_manager.cpp` và các tệp CLI | Triển khai giao diện terminal riêng (`classicMenu()`), hoàn toàn độc lập với lịch sử của dashboard. |

### 3.2. Tầng Python (Phân tích, quan sát sâu & HTTP server)

| Tệp mã nguồn | Vai trò chính |
|---|---|
| `engine.py` | Lớp `Engine` quản lý 2 luồng `collect()`/`consume()`, hàng đợi `maxsize=4`, `RLock`, lớp `Health` (EMA + hysteresis), so sánh Before/After, và điều khiển tiến trình bằng `pidfd`. |
| `observe.py` | `inspect_pid()` đọc scheduling policy, nice, affinity, tối đa 256 FD và ánh xạ socket TCP/UDP; `wait_graph()` dựng đồ thị khóa tệp từ `/proc/locks` và tìm chu trình bằng `graphlib.TopologicalSorter`; `ipc()` quét shared pipe inodes; lớp `Monitor` đọc `hwmon`/`thermal`, GPU, tần số CPU và `powercap/energy_uj`. |
| `inventory.py` | Liệt kê dịch vụ `systemctl` (system read-only; user session hỗ trợ `start`/`stop`/`restart`) và tệp autostart XDG `.desktop` (chỉ chỉnh sửa tệp cá nhân thuộc user hiện tại, sao lưu `.et4291-*.bak`, không bao giờ thực thi trường `Exec`). |
| `dashboard.py` | `ThreadingHTTPServer` chỉ bind `127.0.0.1:0`, bảo vệ bằng đường dẫn token ngẫu nhiên `secrets.token_urlsafe(28)`, CSP chặt và kiểm tra `Origin` + header `X-ET4291: local`. |

### 3.3. Tầng Web Dashboard (12 tab chức năng)
Giao diện gồm `dashboard.html`, `ui.css`, `app.js` và `studio.js`, không phụ thuộc thư viện bên ngoài:
1. **Overview:** Biểu đồ CPU/RAM gần nhất (tối đa 60 mẫu), tiến trình hàng đầu, thiết bị bận nhất và PSI.
2. **Performance:** Phân rã thời gian CPU, tải từng core, bộ nhớ, swap, ổ đĩa khối và giao diện mạng.
3. **Processes:** Lọc, sắp xếp, đóng băng danh sách, duyệt cây tiến trình và xem chi tiết scheduling/memory/thread/FD/socket.
4. **System:** Thông tin kernel, uptime, load average, PSI và chu kỳ đo thực tế.
5. **Startup apps:** Quản lý mục khởi động XDG của người dùng cá nhân.
6. **Users:** Nhóm tiến trình theo UID (có lưu ý về việc RSS có thể đếm lặp trang dùng chung).
7. **Services:** Liệt kê dịch vụ hệ thống (chỉ đọc) và điều khiển dịch vụ người dùng (`systemd --user`).
8. **Hardware:** Tần số CPU, nhiệt độ, công suất gói CPU (`energy_uj`) và mức bận GPU (nếu khả dụng).
9. **IPC & Locks:** Hiển thị pipe dùng chung và đồ thị chờ khóa tệp kèm cảnh báo chu trình.
10. **PID monitor:** Theo dõi riêng 1 tiến trình (60 mẫu) và danh sách biến động tiến trình (tối đa 80 sự kiện).
11. **Diagnostics:** Cảnh báo thông minh, điều khiển `demoWorker` (`pin`/`unpin`/`nice`/`reduce`) và so sánh Trước/Sau.
12. **History:** Lưu/tải lại phiên `ET4291-Session.json` (tối đa 4 MB), xuất báo cáo `ET4291.json` và dữ liệu CSV.

---

## Chương 4. Các công thức tính toán và liên hệ lý thuyết Hệ điều hành

### 4.1. Công thức đo lường chính
Mọi tốc độ đều được tính từ **độ lệch giữa hai lần đọc liên tiếp (delta)** chia cho **thời gian thực tế đã trôi qua ($\Delta t$, giây)**:

- **CPU hệ thống** (cộng 8 trường đầu của `/proc/stat`, không đếm đôi `guest`):
  $$\text{CPU\%} = 100 \times \frac{\Delta\text{total} - \Delta(\text{idle} + \text{iowait})}{\Delta\text{total}}$$
- **CPU tiến trình** (có thể $> 100\%$ với tiến trình đa luồng):
  $$\text{Process CPU\%} = 100 \times \frac{\Delta(\text{utime} + \text{stime})}{\text{CLK\_TCK} \times \Delta t}$$
- **RAM đang dùng** (dựa trên `MemAvailable` để phản ánh chính xác vùng nhớ có thể thu hồi):
  $$\text{RAM\%} = 100 \times \left(1 - \frac{\text{MemAvailable}}{\text{MemTotal}}\right)$$
- **Ổ đĩa khối** (1 sector = 512 B → 1 MiB = 2048 sectors):
  $$\text{Throughput (MiB/s)} = \frac{\Delta\text{sectors}}{2048 \times \Delta t}, \quad \text{IOPS} = \frac{\Delta(\text{reads} + \text{writes})}{\Delta t}$$
  $$\text{Busy\%} = \min\left(100, \frac{\Delta\text{io\_ms}}{10 \times \Delta t}\right), \quad \text{Latency (ms)} = \frac{\Delta(\text{read\_ms} + \text{write\_ms})}{\text{ops}}$$
- **Mạng (KiB/s):** $\Delta\text{bytes} / (1024 \times \Delta t)$.
- **Công suất gói CPU (W):** $\Delta\text{energy\_uj} / (10^6 \times \Delta t)$.
- **Làm mượt EMA trong cảnh báo** dùng hệ số giữ lại giá trị cũ bằng `0,7 ^ Δt`, trong đó Δt tính bằng giây. Với Δt = 1, giá trị mới có trọng số 0,3.
  - Cảnh báo bật khi tích lũy đủ 3 giây bất thường và tắt sau 5 giây bình thường liên tiếp. Gián đoạn lấy mẫu đặt lại bộ đếm thời gian.
  - Ví dụ ngưỡng áp lực CPU: $\text{EMA}_{\text{cpu}} \ge 88\%$ hoặc $\text{PSI}_{\text{cpu}} \ge 20\%$.
- **Phát hiện tăng RSS kéo dài:** Hồi quy tuyến tính trên 10–30 mẫu liên tiếp; cảnh báo khi hệ số góc $\ge 1.0$ MiB/s và $R^2 \ge 0.85$.
- **Chọn ứng viên tiêu thụ cao:** Dùng min-heap `heapq.nlargest(5, ...)` với độ phức tạp $O(n \log 5)$.

### 4.2. Ánh xạ vào các chương học phần ET4291

| Chương | Nội dung áp dụng trong ET4291 |
|---|---|
| **3 (Tiến trình)** | Giao tiếp cha–con qua pipe (`BEGIN`/`END` trên `stdout`, lệnh interval trên `stdin`); cây tiến trình theo cặp `(PID, PPID)`. |
| **4 (Luồng)** | Duyệt TID dưới `/proc/<PID>/task`, theo dõi số luồng và nhân CPU chạy cuối cùng (`lastcpu`). |
| **5 (Lập lịch CPU)** | Điều chỉnh `sched_setaffinity` (ghim/bỏ ghim core) và `setpriority` (tăng `nice` tối đa 19) trên `demoWorker`. |
| **6 (Đồng bộ hóa)** | Dùng `threading.RLock` bảo vệ dữ liệu chung giữa các luồng `consume()`, `drain()` và HTTP handler. |
| **7 (Producer–Consumer)** | Hàng đợi hữu hạn `queue.Queue(maxsize=4)` điều tiết tốc độ giữa bộ thu thập và bộ phân tích. |
| **8 (Deadlock)** | Xây dựng đồ thị chờ khóa tệp `waiter -> blocker` từ `/proc/locks` và phát hiện chu trình bằng `TopologicalSorter`. |
| **9 (Bộ nhớ)** | Theo dõi `VmSize`, `VmRSS`, `RssAnon`, `RssFile`, `RssShmem`, `VmSwap`, `VmPTE`. |
| **10 (Bộ nhớ ảo)** | Phân biệt `pgfault` (minor fault, không cần đọc đĩa) và `pgmajfault` (major fault, phải đọc I/O) kết hợp `MemAvailable`, swap và PSI. |
| **11 (Hệ thống tệp & I/O)** | Thống kê IOPS, băng thông, độ trễ, % bận và đọc bộ lập lịch I/O hiện hành tại `/sys/block/<dev>/queue/scheduler`. |

---

## Chương 5. An toàn, bảo mật và chống sai số

1. **Chống tái sử dụng PID (*PID reuse*):** Toàn bộ hệ thống định danh tiến trình bằng khóa ghép `PID-starttime` (trường thứ 20 sau dấu `)` trong `/proc/<pid>/stat`), tránh gán nhầm lịch sử hay gửi tín hiệu nhầm tiến trình mới.
2. **Gửi tín hiệu an toàn bằng `pidfd`:** Khi thực hiện `SIGSTOP`, `SIGCONT` hoặc `SIGTERM`, hệ thống từ chối nếu chạy dưới quyền `root`, loại trừ tiến trình hệ thống (`0`, `1`), tiến trình sampler, server và chuỗi tiến trình cha của nó, loại trừ zombie (`Z`), sau đó mở `os.pidfd_open(pid)`, xác minh lại `starttime` + `uid`, rồi mới gọi `signal.pidfd_send_signal()`.
3. **Bảo mật HTTP cục bộ:** Server chỉ bind `127.0.0.1`, URL chứa token ngẫu nhiên, đặt header `Content-Security-Policy` chặt, `X-Frame-Options: DENY`, `Referrer-Policy: no-referrer`, và yêu cầu khớp cả `Origin` lẫn `X-ET4291: local` cho mọi `POST /action`.
4. **An toàn với autostart & dịch vụ:** Không bao giờ thực thi lệnh `Exec` trong `.desktop`; kiểm tra không đi qua symlink, đúng quyền sở hữu, sao lưu tệp gốc `.et4291-*.bak`, và ghi đè nguyên tử (`os.replace`). Với `systemd`, chỉ cho phép thao tác các dịch vụ `user` đã nạp sẵn.
5. **Đảm bảo tính trung thực của thí nghiệm Before/After:** Khi giảm tải `demoWorker`, hệ thống cố định chu kỳ lấy mẫu, lấy trung bình theo thời lượng của 5 mẫu trước, **bỏ qua 2 mẫu chuyển tiếp** (`from = self.seq + 3`), rồi lấy trung bình theo thời lượng của 5 mẫu sau; đồng thời báo cáo cả CPU% lẫn số khối công việc (*work blocks*) để không đánh đồng “giảm tải” với “tăng hiệu năng”.

---

## Chương 6. Kiểm thử, kịch bản trình diễn và đánh giá

### 6.1. Bộ kiểm thử tự động
Dự án có 3 lớp kiểm thử thực thi qua lệnh:
```bash
make -j2 test && python3 check_interval.py
```
- **`tests.cpp` (C++ unit tests):** Kiểm tra làm sạch chuỗi `clean()`, đọc `/proc/self`, đếm luồng, hồi quy tuyến tính `fit()`, tính CPU `delta()` (gồm cả trường hợp đổi `starttime` do PID reuse), và bộ phát hiện bất thường `Detector`.
- **`smoke.sh` (Smoke test):** Chạy `./taskmanager --snapshot` đảm bảo xuất đúng thẻ kết thúc `END`.
- **`test_engine.py` & `test_v4.py` (Python unittest):** Kiểm tra dữ liệu thiếu (`None`), cảnh báo áp lực CPU/IO/network, chống PID reuse, đánh dấu Before/After, điều khiển tiến trình con bằng `pidfd` (`pause`/`resume`/`term`), tính nhất quán cộng tổng 5 thành phần thời gian CPU, `wait_graph` bắt chu trình deadlock, hàng đợi `605+` mẫu giới hạn `window=600`/`pid_history=60`, điều khiển `demoWorker` (`pin`/`unpin`/`nice`), bảo vệ đường dẫn `.desktop`/symlink, kiểm tra `systemctl --user` (mock), và giao thức đổi chu kỳ `'124'`.
- **`check_interval.py`:** Chạy trực tiếp trên tiến trình `./taskmanager --stream`, kiểm chứng trung vị chu kỳ thực tế khi chuyển lần lượt `500 ms → 1000 ms → 2000 ms` nằm trong sai số `< 150 ms`.

#### Kết quả phiên bản gốc trước khi nâng cấp
| Hạng mục kiểm thử | Kết quả |
|---|---|
| Biên dịch C++17 (`-std=c++17 -O1 -Wall -Wextra -Wpedantic -pthread`) | Thành công (0 cảnh báo, 0 lỗi) |
| Unit test C++ (`./tests`) | **Đạt** (`C++ OK`) |
| Smoke test (`sh smoke.sh` → `./taskmanager --snapshot`) | **Đạt** (xuất đúng `END`) |
| Python unit tests (`test_engine`, `test_v4`) | **15/15 test đạt** trong `1.332s` |
| `check_interval.py` (đặt `500 ms` / `1000 ms` / `2000 ms`) | Trung vị đo thực tế: **503.4 ms** / **1003.1 ms** / **2004.4 ms** (sai lệch ~3–4 ms) |

#### Kiểm chứng bản nâng cấp Process Explorer

Chọn một dòng trong Processes để theo dõi CPU, RSS và các tab chi tiết. Mỗi lần cập nhật đối chiếu PID và thời điểm khởi tạo. Tab Threads ghép TID với thời điểm khởi tạo của luồng để tính chênh lệch CPU giữa hai lần quan sát. Tab Memory đọc `smaps_rollup` theo yêu cầu. USS ước tính bằng Private_Clean + Private_Dirty, chưa tính các trang hugetlb riêng. Tốc độ chuyển ngữ cảnh trong Scheduling thuộc luồng chính. Locks chỉ liệt kê quan hệ chờ khóa tệp có PID xác định.

Bộ thu ưu tiên dữ liệu mới khi bốn vị trí chờ đã đầy. Mỗi gói bị loại đều được đếm và gọi `task_done()`. Nếu phát hiện mất gói, ứng dụng hủy phép so sánh đang diễn ra. Tab IPC hiển thị độ trễ hàng đợi, thời gian chờ RLock, thời gian phân tích và tuổi mẫu tại lúc máy chủ trả trạng thái.

Worker gửi số khối công việc tích lũy cùng mốc thời gian đơn điệu sau mỗi vòng khoảng 100 ms. Mỗi mẫu dùng bộ đếm mới nhất tính đến mốc lấy mẫu C++. Thông lượng bằng tổng chênh lệch số khối chia tổng thời gian giữa các mốc worker hợp lệ. Khi thiếu mốc, bỏ kết quả thông lượng của cửa sổ đó. Ranh giới đo do worker báo có thể lệch với thời điểm đọc CPU.

Kết quả một lần chạy trên môi trường Linux phát triển. `make test` đạt kiểm thử C++, kiểm tra bản ghi END và 21/21 kiểm thử Python. Hai phép đo dưới đây dùng `check_interval.py` và `check_work.py` trong các lượt chạy riêng.

| Chu kỳ đặt (ms) | Trung vị đo (ms) | Trước (khối/s) | Sau (khối/s) |
|---:|---:|---:|---:|
| 500 | 501,9 | 49.210,63 | 11.791,45 |
| 1.000 | 1.002,4 | 45.585,32 | 10.947,64 |
| 2.000 | 2.008,3 | 45.326,36 | 10.355,82 |

Giảm thời gian bận từ 82 xuống 20 ms mỗi vòng cũng giảm lượng công việc hoàn thành. Kết quả thay đổi theo tải nền và cấu hình CPU.

Với `python3 benchmark_monitor.py --frames 1000`, phép đo trực tiếp kéo dài 12 giây ở chu kỳ 500 ms. Có 23 mẫu, mẫu cuối quan sát 30 tiến trình, không bỏ mẫu. Sampler và Python engine dùng trung bình 0,75% một CPU logic. Tổng RSS cuối lượt là 15,1 MiB, có thể tính trùng trang chia sẻ. Thời gian quét p95 là 5,345 ms. Phép đo này không bao gồm trình duyệt và HTTP server.

| Số dòng PID mô phỏng mỗi khung | Tuần tự (dòng/s) | Qua hàng đợi (dòng/s) | Chờ khóa p95 (ms) |
|---:|---:|---:|---:|
| 100 | 255.760 | 206.067 | 0,00348 |
| 500 | 271.839 | 147.716 | 0,00676 |
| 1.000 | 178.056 | 149.070 | 0,00585 |

Mỗi chế độ xử lý 1.000 khung. Ở mức lớn nhất, mỗi chế độ phân tích một triệu dòng PID giả lập trong Python. Replay chặn khi đầy để hai chế độ xử lý cùng lượng dữ liệu. p95 lấy trên 600 khung cuối, không có HTTP tranh khóa. Chi phí hàng đợi khiến bản đa luồng chậm hơn trong lượt đo này. Mục đích của hàng đợi trên ứng dụng thật là tách I/O và phân tích, giới hạn dữ liệu chờ. Kết quả không đo thời gian quét 1.000 tiến trình thật và không chứng minh hệ thống không bao giờ gặp race condition hay deadlock.

### 6.2. Kịch bản trình diễn 15 phút (tóm tắt từ `DEFENSE_GUIDE.md`)
1. **0–2 phút:** Khởi chạy `bash start.sh`, đổi chu kỳ 0.5s / 1s / 2s và đối chiếu chu kỳ đo thực tế ở tab *System*.
2. **2–4 phút:** Trình bày tab *Performance* (phân loại CPU, `MemAvailable`, page faults, IOPS, throughput).
3. **4–6 phút:** Mở cây tiến trình, kiểm tra một PID cụ thể (scheduling, memory, threads, FD, sockets).
4. **6–10 phút:** Chạy `demoWorker` ở tab *Diagnostics*, thử ghim CPU, tăng `nice`, theo dõi tại *PID monitor*; sau đó chạy thí nghiệm Before/After khi giảm tải (`duty` 82 ms → 20 ms) và phân tích cả CPU% lẫn *work blocks*.
5. **10–12 phút:** Làm mới *IPC & Locks*, giải thích shared pipes và giới hạn của đồ thị khóa tệp.
6. **12–15 phút:** Lưu phiên `ET4291-Session.json`, phát lại một đỉnh tải, xuất báo cáo `ET4291.json` và tổng kết giới hạn.

### 6.3. Giới hạn thực tế của giải pháp
- **Đồ thị deadlock không bao quát toàn bộ:** `/proc/locks` chỉ phản ánh khóa tệp do kernel quản lý; không phát hiện được khóa nội bộ trong user-space (ví dụ `pthread_mutex`).
- **Tổng RSS theo người dùng có thể lớn hơn RAM thực:** Vì các trang nhớ dùng chung được tính trong RSS của từng tiến trình sử dụng chúng.
- **Tăng RSS không đồng nghĩa memory leak:** Một ứng dụng nạp bộ nhớ đệm hợp lệ vẫn có thể đạt ngưỡng `≥ 1 MiB/s` và `R² ≥ 0.85`.
- **Tiến trình sống rất ngắn** có thể kết thúc giữa hai lần lấy mẫu và không xuất hiện trong lịch sử.
- **Độ phân giải thời gian** phụ thuộc chu kỳ lấy mẫu. Ví dụ khi lấy mẫu mỗi 2 giây, điều kiện 3 giây được kiểm tra ở mốc 4 giây.

---

## Chương 7. Kết luận và hướng phát triển

### 7.1. Kết luận
Dự án **ET4291 Linux Task Manager** đã xây dựng hoàn chỉnh một công cụ giám sát và chẩn đoán tiến trình Linux theo thời gian thực với kiến trúc 3 tầng rõ ràng, sử dụng trực tiếp giao diện `/proc`, `/sys`, `pidfd` và không phụ thuộc thư viện ngoài. Các bài kiểm thử tự động bao phủ từ tính toán delta ở C++, quản lý luồng & cảnh báo ở Python, cho tới an toàn thao tác hệ thống.

### 7.2. Hướng phát triển
- Tích hợp **eBPF / `perf` tracepoints** (tùy chọn khi có quyền) để bắt được các tiến trình sống cực ngắn và các điểm nghẽn khóa user-space mà `/proc` không quan sát được.
- Bổ sung theo dõi **cgroups v2** và container namespace (Docker/Podman).
- Lưu trữ lịch sử dài hạn vào **SQLite** có nén/xoay vòng thay vì chỉ giữ 600 mẫu trong RAM.
- Hợp nhất dần phần tiện ích cốt lõi với chế độ terminal cổ điển để giảm trùng lặp mã nguồn.

---

## Tài liệu tham khảo
1. Tài liệu kernel Linux — The `/proc` Filesystem (`stat`, `meminfo`, `diskstats`, `vmstat`, `locks`, `pressure`, `PID/stat`, `PID/status`, `PID/fd`, `net/tcp`).
2. Linux manual pages: `pidfd_open(2)`, `pidfd_send_signal(2)`, `sched_setaffinity(2)`, `setpriority(2)`, `statvfs(3)`, `poll(2)`.
3. Giáo trình môn Hệ điều hành (ET4291) — các chương 3 đến 11 về tiến trình, luồng, lập lịch, đồng bộ hóa, deadlock, quản lý bộ nhớ và I/O.
4. Tài liệu nội bộ dự án: `README.md`, `DEFENSE_GUIDE.md`.
