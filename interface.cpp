#include "linux_api.hpp"
int classicMenu() {
  writeLog("PROGRAM_START", "SUCCESS", "Task Manager started");

  // Only show a compact overview when starting.
  // Full process listing is available in menu 1.
  long long memTotal = 0;
  long long memAvailable = 0;
  long long swapTotal = 0;
  long long swapFree = 0;
  getMemoryInfo(memTotal, memAvailable, swapTotal, swapFree);

  double load1 = 0.0;
  double load5 = 0.0;
  double load15 = 0.0;
  getLoadAverage(load1, load5, load15);

  cout << fixed << setprecision(2);
  cout << "\n============================================================\n";
  cout << "          ET4291 Linux Task Manager\n";
  cout << "============================================================\n";
  cout << "CPU usage   : " << getCpuUsage() << "%\n";
  cout << "RAM usage   : " << (memTotal - memAvailable) / 1048576.0 << " / "
       << memTotal / 1048576.0 << " GiB\n";
  cout << "Swap usage  : " << (swapTotal - swapFree) / 1048576.0 << " / "
       << swapTotal / 1048576.0 << " GiB\n";
  cout << "Uptime      : " << getUptime() << "\n";
  cout << "Load average: " << load1 << " " << load5 << " " << load15 << "\n";
  cout << "Processes   : " << countProcesses() << "\n";
  cout << "============================================================\n";
  cout << "Select menu 1 to view the complete process list.\n";

  vector<ProcessInfo> processes;

  // ===== V4: PROCESS MANAGER =====

  int choice = 0;

  do {
    cout << "\n========== PROCESS MANAGER ==========" << endl;

    cout << "1. Show all processes" << endl;
    cout << "2. Search by PID or Name" << endl;
    cout << "3. Filter by State" << endl;

    cout << "4. Sort by PID Ascending" << endl;
    cout << "5. Sort by Name" << endl;
    cout << "6. Sort by CPU% High to Low" << endl;
    cout << "7. Sort by MEM% High to Low" << endl;

    cout << "8. Sort by PID Descending" << endl;
    cout << "9. Sort by CPU% Low to High" << endl;
    cout << "10. Sort by MEM% Low to High" << endl;
    cout << "11. Search Name Contains (Case-Insensitive)" << endl;
    cout << "12. Terminate Process (SIGTERM)" << endl;
    cout << "13. Kill Process (SIGKILL)" << endl;
    cout << "14. Stop Process (SIGSTOP)" << endl;
    cout << "15. Continue Process (SIGCONT)" << endl;
    cout << "16. Show Full Process Tree" << endl;
    cout << "17. Show Process Subtree by PID" << endl;
    cout << "18. Show Parent Chain by PID" << endl;
    cout << "19. Show Direct Children by PID" << endl;
    cout << "20. Realtime System Monitor" << endl;
    cout << "21. Realtime Process Monitor" << endl;
    cout << "23. Show Process Details by PID" << endl;
    cout << "24. Show Process Priority / Nice" << endl;
    cout << "25. Change Process Nice Value" << endl;
    cout << "26. Show Activity Log" << endl;
    cout << "27. Show Open File Descriptors" << endl;
    cout << "28. Show File Descriptor Details" << endl;
    cout << "29. Show File Descriptor Statistics" << endl;
    cout << "30. Record Performance History" << endl;
    cout << "31. Show Performance History" << endl;
    cout << "32. Export Performance History to CSV" << endl;
    cout << "33. Export Performance History to JSON" << endl;
    cout << "35. Monitor Resource Alerts" << endl;
    cout << "36. Show Resource Alert History" << endl;
    cout << "37. Generate System Summary Report" << endl;

    cout << "38. Monitor CPU Per Core" << endl;
    cout << "39. Detect New and Exited Processes" << endl;
    cout << "40. Process State Statistics" << endl;
    cout << "41. Monitor Process I/O" << endl;
    cout << "42. CPU User / System Time Analysis" << endl;
    cout << "43. Process Scheduling Policy / Priority" << endl;
    cout << "44. Advanced Process Memory Analysis" << endl;
    cout << "45. Detect Zombie Processes" << endl;
    cout << "46. Check Process Permissions" << endl;
    cout << "47. Monitor One PID Realtime" << endl;
    cout << "48. Smart Resource Alerts (EWMA/Z-score/CUSUM)" << endl;
    cout << "0. Quit" << endl;

    cout << "Choose: ";
    cin >> choice;
    if (cin.eof() && cin.fail())
      return 0;
    if (cin && choice >= 1 && choice <= 19 && (choice < 12 || choice > 15))
      processes = collectProcessSnapshot();

    // ===== V11: HANDLE INVALID MENU INPUT =====
    if (cin.fail()) {

      cin.clear();

      cin.ignore(numeric_limits<streamsize>::max(), '\n');

      cout << "Invalid input. Please enter a number." << endl;

      writeLog("INVALID_MENU_INPUT", "FAILED", "Menu input was not a number");

      continue;
    }
    // ===== 1. SHOW ALL =====

    // ===== 1. SHOW ALL =====
    if (choice == 1) {
      printProcessHeader();

      for (const auto &p : processes) {
        printProcess(p);
      }
    }

    // ===== 2. SEARCH BY PID OR NAME =====
    // ===== 2. SEARCH BY PID OR NAME =====
    else if (choice == 2) {
      string keyword;

      cout << "Enter PID or Name: ";
      cin >> keyword;

      bool found = false;

      printProcessHeader();

      if (isNumber(keyword)) {
        // ===== V11: CHECK PID OUT OF RANGE =====
        string maxPidText = to_string(numeric_limits<int>::max());

        if (keyword.size() > maxPidText.size() ||
            (keyword.size() == maxPidText.size() && keyword > maxPidText)) {
          cout << "PID is too large." << endl;

          writeLog("INVALID_PID_INPUT", "FAILED",
                   "Search PID out of range: " + keyword);

          continue;
        }
        int searchPid = stoi(keyword);

        for (const auto &p : processes) {
          if (p.pid == searchPid) {
            printProcess(p);
            found = true;
            break;
          }
        }
      }

      else {
        for (const auto &p : processes) {
          if (p.name.find(keyword) != string::npos) {
            printProcess(p);
            found = true;
          }
        }
      }

      if (!found) {
        cout << "No matching process found." << endl;
      }
    }

    // ===== 3. FILTER BY STATE =====
    // ===== 3. FILTER BY STATE =====
    else if (choice == 3) {
      char stateFilter;

      cout << "Enter state (R/S/D/T/Z): ";
      cin >> stateFilter;

      stateFilter = toupper(stateFilter);

      int stateCount = 0;

      printProcessHeader();

      for (const auto &p : processes) {
        if (!p.state.empty() && toupper(p.state[0]) == stateFilter) {
          printProcess(p);

          stateCount++;
        }
      }

      if (stateCount == 0) {
        cout << "No process with this state." << endl;
      }

      cout << "Total processes in state " << stateFilter << ": " << stateCount
           << endl;
    }

    // ===== 4. SORT BY PID ASCENDING =====
    else if (choice == 4) {
      sort(processes.begin(), processes.end(),
           [](const ProcessInfo &a, const ProcessInfo &b) {
             return a.pid < b.pid;
           });

      printProcessHeader();

      for (const auto &p : processes) {
        printProcess(p);
      }
    }

    // ===== 5. SORT BY NAME =====
    // ===== 5. SORT BY NAME =====

    else if (choice == 5) {
      sort(processes.begin(), processes.end(),
           [](const ProcessInfo &a, const ProcessInfo &b) {
             
             if (a.name != b.name) {
               return a.name < b.name;
             }

             return a.pid < b.pid;
           });

      printProcessHeader();

      for (const auto &p : processes) {
        printProcess(p);
      }
    }

    // ===== 6. SORT BY CPU HIGH TO LOW =====
    // ===== 6. SORT BY CPU =====
    else if (choice == 6) {
      sort(processes.begin(), processes.end(),
           [](const ProcessInfo &a, const ProcessInfo &b) {
             if (a.cpuPercent != b.cpuPercent) {
               return a.cpuPercent > b.cpuPercent;
               
             }

             return a.pid > b.pid;
             
           });

      printProcessHeader();

      for (const auto &p : processes) {
        printProcess(p);
      }
    }

    // ===== 7. SORT BY MEMORY HIGH TO LOW =====
    // ===== 7. SORT BY MEMORY HIGH TO LOW =====
    else if (choice == 7) {
      sort(processes.begin(), processes.end(),
           [](const ProcessInfo &a, const ProcessInfo &b) {
             if (a.memPercent != b.memPercent) {
               return a.memPercent > b.memPercent;
               
             }

             return a.pid > b.pid;
             
           });

      printProcessHeader();

      for (const auto &p : processes) {
        printProcess(p);
      }
    }

    // ===== 8. SORT BY PID DESCENDING =====
    else if (choice == 8) {
      sort(processes.begin(), processes.end(),
           [](const ProcessInfo &a, const ProcessInfo &b) {
             return a.pid > b.pid;
           });

      printProcessHeader();

      for (const auto &p : processes) {
        printProcess(p);
      }
    }

    // ===== 9. SORT BY CPU LOW TO HIGH =====
    // ===== 9. SORT BY CPU LOW TO HIGH =====
    else if (choice == 9) {
      sort(processes.begin(), processes.end(),
           [](const ProcessInfo &a, const ProcessInfo &b) {
             if (a.cpuPercent != b.cpuPercent) {
               return a.cpuPercent < b.cpuPercent;
               
             }

             return a.pid < b.pid;
             
           });

      printProcessHeader();

      for (const auto &p : processes) {
        printProcess(p);
      }
    }

    // ===== 10. SORT BY MEMORY LOW TO HIGH =====
    // ===== 10. SORT BY MEMORY LOW TO HIGH =====
    else if (choice == 10) {
      sort(processes.begin(), processes.end(),
           [](const ProcessInfo &a, const ProcessInfo &b) {
             if (a.memPercent != b.memPercent) {
               return a.memPercent < b.memPercent;
               
             }

             return a.pid < b.pid;
             
           });

      printProcessHeader();

      for (const auto &p : processes) {
        printProcess(p);
      }
    }
    // ===== 11. SEARCH NAME CONTAINS - CASE INSENSITIVE =====
    else if (choice == 11) {
      string keyword;

      cout << "Enter part of process name: ";

      cin >> ws;
      getline(cin, keyword);

      string keywordLower = keyword;

      transform(keywordLower.begin(), keywordLower.end(), keywordLower.begin(),
                [](unsigned char c) { return tolower(c); });

      vector<ProcessInfo> matches;

      for (const auto &p : processes) {
        
        string nameLower = p.name;

        transform(nameLower.begin(), nameLower.end(), nameLower.begin(),
                  [](unsigned char c) { return tolower(c); });

        if (nameLower.find(keywordLower) != string::npos) {
          matches.push_back(p);
        }
      }

      sort(matches.begin(), matches.end(),
           [](const ProcessInfo &a, const ProcessInfo &b) {
             return a.pid < b.pid;
           });

      printProcessHeader();

      for (const auto &p : matches) {
        printProcess(p);
      }

      cout << "Total matching processes: " << matches.size() << endl;

      if (matches.empty()) {
        cout << "No matching process name found." << endl;
      }
    } else if (choice >= 12 && choice <= 15) {
      cin.ignore(numeric_limits<streamsize>::max(), '\n');
      int signals[] = {SIGTERM, SIGKILL, SIGSTOP, SIGCONT};
      try {
        et::control(signals[choice - 12]);
      } catch (const exception &e) {
        cerr << e.what() << endl;
      }
    }
    // ===== 16. SHOW FULL PROCESS TREE =====
    else if (choice == 16) {
      printFullProcessTree(processes);
    }
    // ===== 17. SHOW PROCESS SUBTREE BY PID =====
    else if (choice == 17) {
      string pidInput;

      cout << "Enter root PID: ";
      cin >> pidInput;

      const ProcessInfo *target = findProcessByPidText(processes, pidInput);

      if (target == nullptr) {
        cout << "PID " << pidInput << " not found." << endl;
      } else {
        cout << "\n========== PROCESS SUBTREE ==========" << endl;

        printSubtreeRecursive(processes, target->pid, 0);
      }
    }
    // ===== 18. SHOW PARENT CHAIN BY PID =====
    else if (choice == 18) {
      string pidInput;

      cout << "Enter PID: ";
      cin >> pidInput;

      const ProcessInfo *target = findProcessByPidText(processes, pidInput);

      if (target == nullptr) {
        cout << "PID " << pidInput << " not found." << endl;
      } else {
        printParentChain(processes, target->pid);
      }
    }
    // ===== 19. SHOW DIRECT CHILDREN BY PID =====
    else if (choice == 19) {
      string pidInput;

      cout << "Enter parent PID: ";
      cin >> pidInput;

      const ProcessInfo *target = findProcessByPidText(processes, pidInput);

      if (target == nullptr) {
        cout << "PID " << pidInput << " not found." << endl;
      } else {
        cout << "\nDirect children of " << target->name << " (PID "
             << target->pid << "):" << endl;

        printDirectChildren(processes, target->pid);
      }
    }
    // ===== 20. REALTIME SYSTEM MONITOR =====
    else if (choice == 20) {
      realtimeSystemMonitor();
    }

    // ===== 21. REALTIME PROCESS MONITOR =====
    else if (choice == 21) {
      realtimeProcessMonitor();
    }

    // ===== 23. PROCESS DETAILS =====
    else if (choice == 23) {
      showProcessDetailsByPid();
    }
    // ===== 24. SHOW PRIORITY / NICE =====
    else if (choice == 24) {
      showProcessPriority();
    }
    // ===== 25. CHANGE PROCESS NICE VALUE =====
    else if (choice == 25) {
      changeProcessNiceValue();
    }
    // ===== 26. SHOW ACTIVITY LOG =====
    else if (choice == 26) {
      showActivityLog();
    }

    // ===== 27. SHOW OPEN FILE DESCRIPTORS =====
    else if (choice == 27) {
      showOpenFileDescriptorsByPid();
    }
    // ===== 28. SHOW FILE DESCRIPTOR DETAILS =====
    else if (choice == 28) {
      showFileDescriptorDetails();
    }
    // ===== 29. SHOW FILE DESCRIPTOR STATISTICS =====
    else if (choice == 29) {
      showFileDescriptorStatistics();
    }
    // ===== 30. RECORD PERFORMANCE HISTORY =====
    else if (choice == 30) {
      recordPerformanceHistory();
    }

    // ===== 31. SHOW PERFORMANCE HISTORY =====
    else if (choice == 31) {
      showPerformanceHistory();
    }

    // ===== 32. EXPORT PERFORMANCE HISTORY TO CSV =====
    else if (choice == 32) {
      exportPerformanceHistoryToCSV();
    }

    // ===== 33. EXPORT PERFORMANCE HISTORY TO JSON =====
    else if (choice == 33) {
      exportPerformanceHistoryToJSON();
    }

    // ===== 35. MONITOR RESOURCE ALERTS =====
    else if (choice == 35) {
      monitorResourceAlerts();
    }

    // ===== 36. SHOW RESOURCE ALERT HISTORY =====
    else if (choice == 36) {
      showResourceAlertHistory();
    }

    // ===== 37. GENERATE SYSTEM SUMMARY REPORT =====
    else if (choice == 37) {
      generateSystemSummaryReport();
    }

    // ===== 38. MONITOR CPU PER CORE =====
    else if (choice == 38) {
      monitorPerCoreCpu();
    }
    // ===== 39. DETECT NEW AND EXITED PROCESSES =====
    else if (choice == 39) {
      watchProcessLifecycle();
    }
    // ===== 40. PROCESS STATE STATISTICS =====
    else if (choice == 40) {
      showStateStatistics();
    }
    // ===== 41. MONITOR PROCESS I/O =====
    else if (choice == 41) {
      monitorProcessIo();
    }
    // ===== 42. CPU USER / SYSTEM ANALYSIS =====
    else if (choice == 42) {
      monitorCpuUserSystem();
    }
    // ===== 43. PROCESS SCHEDULING POLICY =====
    else if (choice == 43) {
      showSchedulingInfo();
    }
    // ===== 44. ADVANCED PROCESS MEMORY =====
    else if (choice == 44) {
      showAdvancedMemory();
    }
    // ===== 45. DETECT ZOMBIE PROCESSES =====
    else if (choice == 45) {
      detectZombies();
    }
    // ===== 46. CHECK PROCESS PERMISSIONS =====
    else if (choice == 46) {
      checkProcessPermission();
    }
    // ===== 47. MONITOR ONE PID REALTIME =====
    else if (choice == 47) {
      monitorOnePid();
    } else if (choice == 48) {
      try {
        et::monitor(30);
      } catch (const exception &e) {
        cerr << e.what() << endl;
      }
    }
    // ===== INVALID CHOICE =====

    else if (choice != 0) {
      cout << "Invalid choice!" << endl;
    }

  } while (choice != 0);

  writeLog("PROGRAM_EXIT", "SUCCESS", "Task Manager exited normally");

  return 0;
}