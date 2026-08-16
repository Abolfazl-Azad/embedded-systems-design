# Embedded Systems Design Portfolio

This repository contains a collection of advanced projects and exercises focused on Embedded Systems Design, Hardware/Software Co-design, and Digital Signal Processing (DSP) architectures. The projects transition from standalone C++ software implementations to full system-level hardware modeling using **SystemC**.

## Project Architecture & Modules

### 1. FIR Filter Software Implementation (`fir_filter/`)
This module implements a finite impulse response (FIR) filter purely in C++ to process audio signals. It serves as the algorithmic foundation before moving to hardware acceleration.
- **FIR Filter Engine (`fir_filter.cpp`):** Implements the DSP filtering logic using Q1.15 fixed-point arithmetic for optimized hardware-like calculations. It loads coefficients and noisy signals, processes them, and outputs the filtered data.
- **Audio Utilities:** Custom C++ scripts (`txt_to_wav.cpp`, `wav_to_txt.cpp`) built to parse `.wav` audio binaries into raw integer text arrays and vice versa, enabling seamless verification of the filter on real audio samples.
- **Documentation:** Included specifications for RTL IP cores and the mathematical properties of the chosen FIR filter design.

### 2. SystemC Hardware Architectures (`embedded_system/`)
This directory models full System-on-Chip (SoC) architectures utilizing the **SystemC** library. It demonstrates two distinct communication topologies for integrating a CPU with memory and hardware accelerators.

#### A. System with Bus Interface (`system_with_bus_interface/`)
Models a traditional shared-bus architecture where all modules compete for access to a common data and address bus.
- **Memory Map:** Components are strictly memory-mapped (e.g., Main Memory at `0x0000`, MMA at `0x8000`, DMA at `0x8008`, PIC at `0x8010`, etc.).
- **Hardware Accelerators:** 
  - **FIRAcc & FIRDMA:** A hardware implementation of the FIR filter alongside a dedicated DMA engine to stream data in and out via `sc_fifo` channels.
  - **MatMulAcc (MMA):** A Matrix Multiplication hardware accelerator.
- **Programmable Interrupt Controller (PIC):** A custom PIC module that handles interrupt requests (IRQs) from the DMA, MMA, and FIR accelerators, vectoring them to the CPU via `INT` and `INTA_bar` lines.
- **Processors:** Implements `SayacInterface` and `processorWithPIC` acting as the master CPU managing the hardware stack.
- **Verification:** Comprehensive SystemC testbenches (`*TB.cpp`) to simulate bus arbitration and validate data integrity.

#### B. System with Channel Interface (`system_with_channel_interface/`)
Explores an alternative communication paradigm utilizing point-to-point channel interfaces (FIFOs, TLM-like transactors) rather than a shared bus.
- **Transactors:** Uses Master/Slave transactor models (`Transactor.cpp`, `SlaveTransactor.cpp`) to abstract communication overhead.
- **Concurrency & Throughput:** Demonstrates how decoupled channels can improve simultaneous hardware execution and data streaming to accelerators compared to bus-locking models.
- **Shared IP Cores:** Reuses the core algorithmic logic of the DMA, PIC, and Accelerators, adapted for channel-based signaling.

## Requirements & Dependencies

To build, compile, and run these projects, you will need the following tools:
* **C++ Compiler:** `g++` (GCC) or MSVC with C++11 or higher support.
* **SystemC Library:** The `embedded_system` directories require the Accellera SystemC library installed and linked correctly against the compiler (`-lsystemc`).

## Building & Simulating

### Compiling the Software FIR Filter
Navigate to the `fir_filter` directory.
```bash
cd fir_filter
g++ txt_to_wav.cpp -o txt2wav
g++ wav_to_txt.cpp -o wav_to_txt
g++ fir_filter.cpp -o fir_filter

# Workflow: wav -> txt -> filter -> txt -> wav
```

### Compiling the SystemC Modules
For the hardware models, you must link the SystemC library. Assuming SystemC is installed at `/usr/local/systemc`:
```bash
cd embedded_system/system_with_bus_interface
g++ -I/usr/local/systemc/include -L/usr/local/systemc/lib-linux64 FIR_TB.cpp -lsystemc -o fir_sim
./fir_sim
```

## Note on Ignored Files
Large binaries, executable outputs (`*.exe`), simulator traces, logs (`*.log`), and generated I/O files (`*.txt`, `*.wav`) are excluded via `.gitignore` to keep the repository history clean and performant.

## Project Report
For a deep dive into the design methodology, cycle-accurate simulation results, and architectural tradeoffs, please see the comprehensive **[`final_report.pdf`](./final_report.pdf)** at the root of the repository.
