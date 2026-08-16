# FIR Filter & DMA Integration in the SAYAC Embedded System

![C++](https://img.shields.io/badge/C%2B%2B-11%2B-blue.svg)
![SystemC](https://img.shields.io/badge/SystemC-2.3.0-green.svg)

This repository contains the final project for the **Object-Oriented Modeling of Electronic Circuits** course at the **University of Tehran**. 

The project documents the design, implementation, and integration of a hardware-accelerated audio processing pipeline within the SAYAC embedded system using **SystemC**.

## 🎯 Project Objective
The goal is to filter a noisy audio file (`noisy.txt`, ≈220,500 samples) through a **31-tap FIR hardware accelerator** driven by a dedicated **DMA controller**, and subsequently apply time-scaling algorithms (1×, 2×, and 0.5×) using the processor.

Because the audio file exceeds the 16-bit addressable memory space (64 KB), a **windowed chunking execution flow** was designed: the processor loads 512-sample blocks into RAM, delegates filtering to the hardware accelerator via DMA, and iterates until the entire file is processed.

---

## 🏗️ Incremental Project Structure

The project was developed in five incremental phases:

### Part 1: Standalone FIR Accelerator (FIRAcc)
- **Mathematical Foundation:** Implements a 31-tap discrete-time convolution equation.
- **Q1.15 Fixed-Point Arithmetic:** Uses fixed-point math to avoid costly floating-point hardware (including 64-bit accumulation and saturation).
- **Overlap Buffer:** Uses a dedicated 30-sample overlap buffer to maintain continuity across 512-sample chunks.
- **SystemC Mapping:** Modeled as a Bus Functional Model (BFM) using SystemC FIFOs and threads.

### Part 2: DMA Controller (FIRDMA)
- A dedicated DMA unit bridging system memory and the FIR Accelerator.
- Operates as both a *Target* (CPU-configurable registers) and an *Initiator* (autonomous bus master).
- Communicates with the FIR Accelerator exclusively through SystemC FIFO channels.

### Parts 3 & 4: Full System Integration (Bus Interface)
- Integrates all hardware modules (CPU, Bus Arbiter, Memory, FIRDMA, and FIR Accelerator) into a unified memory-mapped architecture.
- **Processor Firmware:** Uses a *bracketing approach* (acting as a bus master but relying internally on C++ logic) to chunk data, program DMA registers, and service hardware interrupts via a Programmable Interrupt Controller (PIC).
- **Post-Processing:** The CPU performs decimation (2× speed) and interpolation (0.5× speed) on the filtered data.

### Part 5: Transaction Level Modeling (TLM Channel Interface)
- Migrates the physical pin-based arbiter to a TLM approach using a SystemC Channel (`sc_channel`) to dramatically reduce simulation computation time.
- Uses **Master and Slave Transactors** to convert pin-level outputs into channel blocking function calls (`burstRead`, `burstWrite`) and vice versa for legacy peripherals.

---

## 🚀 Compilation & Simulation Instructions

All components are designed to be compiled in a Linux/WSL environment using the **SystemC 2.3.0** library.

### Standalone FIR Filter Testing (C++)
```bash
cd fir_filter
g++ txt_to_wav.cpp -o txt2wav
g++ wav_to_txt.cpp -o wav_to_txt
g++ fir_filter.cpp -o fir_filter
```

### Full System Integration (Bus Interface)
*Requires SystemC to be installed in `/usr/local/systemc-2.3.0` (or update paths accordingly).*
```bash
cd embedded_system/system_with_bus_interface
g++ -I/usr/local/systemc-2.3.0/include -L/usr/local/systemc-2.3.0/lib-linux64 TB.cpp -lsystemc -o tb_sys
LD_LIBRARY_PATH=/usr/local/systemc-2.3.0/lib-linux64 ./tb_sys
```

### Full System Integration (TLM Channel Interface)
```bash
cd embedded_system/system_with_channel_interface
g++ -I/usr/local/systemc-2.3.0/include -L/usr/local/systemc-2.3.0/lib-linux64 TB.cpp busChannel.cpp Transactor.cpp SlaveTransactor.cpp -lsystemc -o tb_sys
LD_LIBRARY_PATH=/usr/local/systemc-2.3.0/lib-linux64 ./tb_sys
```

*Upon execution, the system reads `noisy.txt` and generates `clean.txt`, `clean_0p5x.txt`, and `clean_2x.txt` via the fully hardware-accelerated TLM DMA pipeline.*

---

## 📄 Final Report
For an in-depth dive into the system architecture, memory map, register configurations, and bug fixes, please refer to the [**`final_report.pdf`**](./final_report.pdf) located at the root of the repository.
