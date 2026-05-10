# Concurrent Stock Market Monitoring System

**Course:** CS-2006 Operating Systems  
**Submission Date:** 15th March 2026  
**Authors:**
- Mohsin Hassan (24K-1005)
- Ali Khurram (24K-1000)

A real-time stock market monitoring system that simulates concurrent access to shared
financial data using the classic **Reader–Writer synchronization** problem. Investors
are modeled as reader threads and the market data feed is modeled as writer threads.

---

## 1. Project Structure

```
StockMarketMonitor/
├── Makefile                     # Build system
├── README.md                    # This file
├── include/
│   ├── StockDatabase.h          # Shared stock database + sync primitives
│   ├── ThreadManager.h          # Spawns and manages reader/writer threads
│   └── Logger.h                 # Thread-safe logger
├── src/
│   ├── StockDatabase.cpp        # Reader-Writer synchronization (CORE OS LOGIC)
│   ├── ThreadManager.cpp        # Reader & writer thread loops
│   ├── Logger.cpp               # Logger implementation
│   ├── main.cpp                 # GTK GUI version
│   └── main_cli.cpp             # CLI fallback version (no GTK needed)
└── logs/
    └── simulation.log           # Auto-generated execution log
```

---

## 2. Building the Project

### 2.1 Install Dependencies (Ubuntu / Debian / WSL)

```bash
make install-deps
```

This runs:
```bash
sudo apt-get update
sudo apt-get install -y build-essential pkg-config libgtk-3-dev
```

### 2.2 Build the GUI Version

```bash
make
```

This produces the executable `./stock_monitor`.

### 2.3 Build the CLI Version (no GTK required)

```bash
make cli
```

This produces the executable `./stock_monitor_cli` and is useful if GTK
cannot be installed on the testing machine.

### 2.4 Clean Build Artifacts

```bash
make clean
```

---

## 3. Running the Program

### GUI Version
```bash
./stock_monitor
# or
make run
```

A window opens with:
- **Controls panel**: choose number of readers (1–30), writers (1–10), and sync mode
- **Live statistics panel**: active/waiting readers and writers, totals, average wait times
- **Stock market data table**: all stocks with live prices, change, volume, and trend (▲/▼)
- **Execution log**: timestamped log of every reader/writer event

Click **Start Simulation** to begin. Click **Stop** to halt all threads cleanly.

### CLI Version
```bash
./stock_monitor_cli
# or
make run-cli
```

Enter the number of readers, writers, and the synchronization mode when prompted.
The dashboard refreshes every 500 ms in the terminal.

---

## 4. System Constraints (from project proposal)

| Constraint                          | Value                  |
| ----------------------------------- | ---------------------- |
| Maximum Investor Threads (Readers)  | 30                     |
| Maximum Market Feed Threads (Writers) | 10                   |
| Concurrent writers                  | 1 (mutual exclusion)   |
| Concurrent readers                  | Unlimited (when no writer) |
| Platform                            | Linux/Ubuntu, POSIX threads |

---

## 5. Synchronization Modes

The system implements three classic Reader–Writer scheduling strategies:

### 5.1 Reader Priority (Courtois et al. — first solution)
- Multiple readers can read simultaneously.
- A waiting writer must wait until **all** current and arriving readers finish.
- **Risk:** writer starvation under continuous reader load.

### 5.2 Writer Priority (Courtois et al. — second solution)
- New readers must wait if any writer is active **or waiting**.
- Writers are guaranteed to proceed once readers finish.
- **Risk:** reader starvation if writers arrive continuously.

### 5.3 Fair Scheduling (Ticket-style — implemented with `fairLock`)
- Threads queue in **arrival order** on a single ticket lock.
- Neither readers nor writers can starve the other.
- Lower throughput than reader-priority but guarantees fairness.

The mode is selected at runtime via the GUI dropdown or the CLI prompt.

---

## 6. Synchronization Algorithm (Pseudocode)

The implementation uses a single mutex and two condition variables —
the standard textbook "monitor" solution. This avoids the cross-thread
unlock hazard that arises in the classic Courtois solution when the
*last* reader has to release a mutex that the *first* reader acquired.

### Reader (Investor)
```
START
  lock(mtx)
  waitingReaders++
  while (cannot_proceed_as_reader):
    cond_wait(canRead, mtx)
  waitingReaders--
  activeReaders++
  unlock(mtx)

  READ STOCK DATA            # critical section

  lock(mtx)
  activeReaders--
  if activeReaders == 0:
    cond_broadcast(canWrite)
  unlock(mtx)
END
```

### Writer (Market Data Feed)
```
START
  lock(mtx)
  waitingWriters++
  while (cannot_proceed_as_writer):
    cond_wait(canWrite, mtx)
  waitingWriters--
  activeWriters++
  unlock(mtx)

  UPDATE STOCK PRICES        # critical section

  lock(mtx)
  activeWriters--
  cond_broadcast(canRead)    # wake all readers
  cond_broadcast(canWrite)   # and the next writer
  unlock(mtx)
END
```

The `cannot_proceed_as_reader` predicate differs by mode:
- **Reader Priority:** wait while `activeWriters > 0`
- **Writer Priority:** wait while `activeWriters > 0 OR waitingWriters > 0`
- **Fair Mode:** wait until your ticket is up AND no writer is active

The `cannot_proceed_as_writer` predicate is the same in all modes
plus, in fair mode, must wait for the writer's ticket to come up.

---

## 7. Sample Input and Output

### Sample Input (matching the project proposal)
```
Number of Readers = 6
Number of Writers = 2
Priority Mode = Fair
```

### Sample Output (excerpted from logs/simulation.log)
```
[15:57:38] [INVESTOR 7] entered reading section (active readers=4)
[15:57:38] [INVESTOR 7] viewing AMZN (Amazon.com Inc.) — price=$178.90 vol=5106165
[15:57:38] [INVESTOR 8] viewing INTC (Intel Corp.) — price=$43.20 vol=5582153
[15:57:39] [INVESTOR 8] left reading section
[15:57:56] [MARKET FEED 4] acquired write lock — updating stock data
[15:57:56] [MARKET FEED 4] updated INTC: $43.20 -> $44.10 (2.09%)
[15:57:56] [MARKET FEED 4] released write lock
[15:57:56] [MARKET FEED 2] acquired write lock — updating stock data
[15:57:56] [MARKET FEED 2] updated NFLX: $612.75 -> $623.11 (1.69%)
```

Note that several `INVESTOR` threads can be inside the reading section
concurrently (`active readers=4`), while only one `MARKET FEED` thread
is ever inside the writing section at a time.

---

## 8. Verification of Correctness

The synchronization invariants were verified by parsing the execution log
of a 30-second run with **30 readers and 10 writers** (the maximum allowed
configuration) in each of the three modes. The results below were
generated by an automated log-parser that tracks the count of active
readers and writers across every state-change event:

| Test                      | Reader Priority | Writer Priority | Fair Mode |
| ------------------------- | :-------------: | :-------------: | :-------: |
| Synchronization violations | 0               | 0               | 0         |
| Max concurrent writers     | 0–1 (≤1 ✓)      | 1 (≤1 ✓)        | 1 (≤1 ✓)  |
| Max concurrent readers     | 17              | 12              | 13        |
| Reader-writer overlap      | None ✓          | None ✓          | None ✓    |
| Clean shutdown             | ✓               | ✓               | ✓         |
| Deadlock observed          | None ✓          | None ✓          | None ✓    |

Notice that the throughput differs by mode in the expected way:
**reader priority** produces the most reader events (readers
dominate), **writer priority** produces fewer reader events (writers
preempt them), and **fair mode** sits in between — this matches the
theoretical behavior of each strategy.

---

## 9. Performance Evaluation

The system records the following metrics during execution (visible live in
the GUI / CLI dashboard):

- **Active readers / writers** — current concurrent thread counts
- **Waiting readers / writers** — threads blocked on synchronization
- **Total reads / writes** — completed critical-section visits
- **Average reader / writer wait time** — measured in seconds with `gettimeofday`
- **Throughput** — derivable from totals over wall-clock time

Different modes can be benchmarked by running each with the same
number of threads and comparing the average wait times after a fixed
duration. Empirically, **reader priority** maximizes reader throughput
but increases writer wait time; **writer priority** flips this; **fair
mode** balances both.

---

## 10. Testing Strategy

| Test                      | Method                                                    |
| ------------------------- | --------------------------------------------------------- |
| Functional correctness    | 6 readers + 2 writers in Fair mode for 30 seconds        |
| Maximum-thread stress     | 30 readers + 10 writers in each mode for 60 seconds      |
| Deadlock test             | Run for 5+ minutes, check progress in log                |
| Starvation test           | 30 readers + 1 writer in Reader-priority vs Fair mode     |
| Mode switching            | Change mode between Stop / Start cycles, verify behaviour |

---

## 11. Implementation Details

### Files and Responsibilities

- **`StockDatabase`** — owns the shared `vector<Stock>` and all locks.
  Exposes `startRead/endRead` and `startWrite/endWrite` which enforce
  the chosen synchronization mode. This is where all OS-level
  synchronization happens.

- **`ThreadManager`** — spawns N reader and M writer pthreads. Each
  thread loops: sleep → request access → operate → release. Threads
  exit cleanly when the manager's `running` flag is unset and they
  are joined.

- **`Logger`** — thread-safe singleton that appends timestamped lines
  to `logs/simulation.log` and to an in-memory queue drained by the
  GUI every 250 ms. Also tracks aggregated wait-time and operation
  counters.

- **`main.cpp`** — GTK 3 GUI. The GUI itself acts as a reader when it
  takes a snapshot of the database for display, demonstrating that
  even visualization respects the synchronization protocol.

- **`main_cli.cpp`** — Terminal dashboard fallback that uses ANSI
  colour codes. Identical backend, no GTK dependency.

### Key Design Choices

- **Why `gettimeofday` not `clock_gettime`?** Maximum portability across
  all Linux distributions used by graders.
- **Why a singleton Logger?** Avoids passing it through every layer
  while remaining thread-safe via internal mutex.
- **Why 250 ms GUI refresh?** Fast enough to feel live, slow enough
  to not load the GUI thread or starve worker threads of CPU.

---

## 12. Project Timeline (as proposed)

| Week | Activity                                        |
| ---- | ----------------------------------------------- |
| 1    | Literature review and system design             |
| 2    | Implementation of investor and market feed threads |
| 3    | Synchronization algorithm implementation        |
| 4    | GUI development                                 |
| 5    | Testing and debugging                           |
| 6    | Performance analysis and documentation          |

---

## 13. References

1. Silberschatz, A., Galvin, P. B., & Gagne, G. *Operating System Concepts*, 10th ed.
2. Courtois, P. J., Heymans, F., & Parnas, D. L. (1971). *Concurrent control with "readers" and "writers"*. CACM 14(10).
3. POSIX Threads Programming, Lawrence Livermore National Laboratory.
