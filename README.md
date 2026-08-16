# Embedded Systems Design Portfolio

This repository contains a collection of projects and exercises focused on Embedded Systems Design, Hardware/Software Co-design, and Digital Signal Processing (DSP).

## Project Structure

The repository is organized into the following main components:

### 1. FIR Filter Implementation (`fir_filter/`)
This module focuses on the implementation of a Finite Impulse Response (FIR) filter in C++. 
- **Core Components:** Contains the main C++ implementation of the FIR filter (`fir_filter.cpp`).
- **Utilities:** Includes utility scripts (`txt_to_wav.cpp`, `wav_to_txt.cpp`) for converting between audio formats and text data for easier signal processing and testing.
- **Documentation:** Contains PDF guides detailing the RTL IP Cores and filter specifications.

### 2. Embedded System Interfaces (`embedded_system/`)
This directory explores different architectural interfaces for embedded systems, likely simulated using SystemC or a custom C++ framework.

* **System with Bus Interface (`system_with_bus_interface/`)**
  * Implements an architecture using a shared Bus topology.
  * Contains modules for Direct Memory Access (DMA), Memory controllers, and hardware accelerators (e.g., FIR, Matrix Multiplication).
  * Includes testbenches (`*TB.cpp`) to verify the bus communication and synchronization.

* **System with Channel Interface (`system_with_channel_interface/`)**
  * Implements an architecture using a Channel-based communication topology (FIFO/Channels).
  * Explores the differences in latency, throughput, and synchronization compared to the bus architecture.
  * Contains similar hardware accelerators and testbenches adapted for channel communication.

### 3. Final Report (`final_report.pdf`)
A comprehensive project report documenting the design decisions, architectures, and simulation results for the implemented systems.

## Getting Started

### Prerequisites
To build and run the simulations or C++ files, you will need:
* A standard C++ compiler (e.g., `g++` or MSVC).
* Depending on the framework used in the embedded systems folders, you might need SystemC installed and linked.

### Building
Navigate to the respective directories to compile the source code. For example, for the FIR filter utilities:
```bash
cd fir_filter
g++ txt_to_wav.cpp -o txt2wav
g++ wav_to_txt.cpp -o wav_to_txt
g++ fir_filter.cpp -o fir_filter
```

*(Note: Compiled binaries and large output data files are intentionally ignored via `.gitignore` to keep the repository lightweight.)*
