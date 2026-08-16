#ifndef PROCESSOR_WITH_PIC_H
#define PROCESSOR_WITH_PIC_H

#include <systemc.h>
#include <iostream>
#include <fstream>
#include <string>
#include <vector>
//#include "Bus.h"

template <int N>
SC_MODULE(processorWithPIC)
{
    sc_in<sc_logic> clk;

    sc_out<sc_lv<16>> i_addr;  
    sc_in<sc_lv<16>> i_in;    
    sc_out<sc_lv<16>> i_out; 
    sc_out<sc_logic> i_wr; 
    sc_out<sc_logic> i_rd;  
    sc_in<sc_logic> i_ready;
    
    // PIC Interface
    sc_in<sc_logic> INT;
    sc_out<sc_logic> INTA_bar;

    SC_CTOR(processorWithPIC)
    {
        SC_THREAD(doCPUStuff);
        sensitive << clk;
    }

    void writeToBus(uint16_t address,uint16_t value)
    {
        i_addr = address;
        i_out  = value;
        i_wr = sc_logic_1;
        i_rd = sc_logic_0;

        wait(clk->posedge_event());
        do
        {
            wait(clk->posedge_event());
        }while(i_ready != '1');

        i_wr = sc_logic_0;
        i_rd = sc_logic_0;
        i_addr = 0;
        wait(clk->posedge_event());
    }

    uint16_t readFromBus(uint16_t address)
    {
        i_addr = address;
        i_wr = sc_logic_0;
        i_rd = sc_logic_1;

        wait(clk->posedge_event());
        do
        {
            wait(clk->posedge_event());
        }while(i_ready != '1');

        uint16_t val = i_in.read().to_uint();
        i_wr = sc_logic_0;
        i_rd = sc_logic_0;
        i_addr = 0;
        wait(clk->posedge_event());
        
        return val;
    }

    void waitForInterrupt(uint16_t expected_isr)
    {
        // 1. Wait for PIC to raise INT
        do {
            wait(clk->posedge_event());
        } while (INT.read() == SC_LOGIC_0);

        // 2. Acknowledge the interrupt
        INTA_bar = sc_logic_0;

        // 3. Read which interrupt fired (Base 0x8010 + 4 = 0x8014)
        uint16_t isr = readFromBus(0x8014);

        // 4. Wait for PIC to drop INT before de-asserting INTA_bar
        do {
            wait(clk->posedge_event());
        } while (INT.read() == SC_LOGIC_1);

        // 5. De-assert acknowledge
        INTA_bar = sc_logic_1; 

        if (isr != expected_isr) {
            std::cout << "[CPU] Warning: Expected ISR " << expected_isr << " but got " << isr << std::endl;
        }
    }

    void doCPUStuff()
    {
        INTA_bar = sc_logic_1; // Initialize INTA_bar to high (inactive)
        i_rd = sc_logic_0;
        i_wr = sc_logic_0;
        i_out  = 0;
        i_addr = 0;

        for (int i = 0;i < 5;i++)
            wait(clk->posedge_event());

        // Initialize PIC Vectors
        std::cout << "[CPU] Initializing PIC Vectors..." << std::endl;
        // In System.h, interrupts[2] is firDmaInterrupt, interrupts[3] is firInterrupt
        writeToBus(0x8010 + 2, 2); // Map firDmaInterrupt (port 2) to ISR ID 2
        writeToBus(0x8010 + 3, 3); // Map firInterrupt (port 3) to ISR ID 3

        // 1. Load coeffs to FIR Accelerator
        std::ifstream coeff_file("../../final_OO_spring_1405 (1)/coefficients.txt");
        if (!coeff_file.is_open()) {
            std::cerr << "Error opening coefficients.txt" << std::endl;
            sc_stop();
            return;
        }

        int value;
        int i = 0;
        while (coeff_file >> value && i < 31) {
            writeToBus(0x8020 + 2 + i, (uint16_t)value);
            i++;
        }
        coeff_file.close();
        std::cout << "[CPU] Coefficients loaded to FIR." << std::endl;

        // 2. Open noisy audio file
        std::ifstream sample_file("../../final_OO_spring_1405 (1)/noisy.txt");
        if (!sample_file.is_open()) {
            std::cerr << "Error opening noisy.txt" << std::endl;
            sc_stop();
            return;
        }

        std::ofstream out_clean("clean.txt");
        std::ofstream out_2x("clean_2x.txt");
        std::ofstream out_0p5x("clean_0p5x.txt");

        std::vector<int16_t> samples;
        while (sample_file >> value) {
            samples.push_back((int16_t)value);
        }
        sample_file.close();
        std::cout << "[CPU] Loaded " << samples.size() << " samples from file." << std::endl;

        int total_chunks = samples.size() / 512;
        if (samples.size() % 512 != 0) total_chunks++;

        int sample_idx = 0;
        for (int c = 0; c < total_chunks; c++) {
            int chunk_size = 512;
            std::cout << "[CPU] Processing Chunk " << c << "..." << std::endl;

            // Write 512 samples to Memory at 0x0000
            for (int k = 0; k < chunk_size; k++) {
                int16_t val = (sample_idx < samples.size()) ? samples[sample_idx++] : 0;
                writeToBus(0x0000 + k, (uint16_t)val);
            }

            // DMA: Mem -> FIR
            writeToBus(0x8015 + 2, 0x0000); // Base Address = 0
            // Burst Count=1, Size=512, Dir=0, En=1 -> 0x1801
            writeToBus(0x8015 + 0, 0x1801); 
            
            // Wait for DMA interrupt (ISR 2)
            waitForInterrupt(2);

            // Start FIR Accelerator
            writeToBus(0x8020 + 0, 1);
            
            // Wait for FIR interrupt (ISR 3)
            waitForInterrupt(3);

            // DMA: FIR -> Mem
            writeToBus(0x8015 + 2, 0x0400); // Base Address = 1024 (0x0400)
            // Burst Count=1, Size=512, Dir=1, En=1 -> 0x1803
            writeToBus(0x8015 + 0, 0x1803);
            
            // Wait for DMA interrupt (ISR 2)
            waitForInterrupt(2);

            // Read filtered data from memory and save
            for (int k = 0; k < chunk_size; k++) {
                int16_t filtered_val = (int16_t)readFromBus(0x0400 + k);
                out_clean << filtered_val << std::endl;
            }

            // 2x Scaling: Drop every other sample
            for (int k = 0; k < 256; k++) {
                int16_t val_2x = (int16_t)readFromBus(0x0400 + k * 2);
                writeToBus(0x0800 + k, (uint16_t)val_2x);
            }
            for (int k = 0; k < 256; k++) {
                out_2x << (int16_t)readFromBus(0x0800 + k) << std::endl;
            }

            // 0.5x Scaling: Insert mean between consecutive samples
            for (int k = 0; k < 511; k++) {
                int16_t v1 = (int16_t)readFromBus(0x0400 + k);
                int16_t v2 = (int16_t)readFromBus(0x0400 + k + 1);
                int16_t mean = (v1 + v2) / 2;
                writeToBus(0x0C00 + k * 2, (uint16_t)v1);
                writeToBus(0x0C00 + k * 2 + 1, (uint16_t)mean);
            }
            int16_t v_last = (int16_t)readFromBus(0x0400 + 511);
            writeToBus(0x0C00 + 1022, (uint16_t)v_last);

            for (int k = 0; k < 1023; k++) {
                out_0p5x << (int16_t)readFromBus(0x0C00 + k) << std::endl;
            }
        }

        out_clean.close();
        out_2x.close();
        out_0p5x.close();
        
        std::cout << "\n========================================" << std::endl;
        std::cout << "[CPU] Finished ALL processing with PIC!" << std::endl;
        std::cout << "========================================" << std::endl;
        sc_stop();
    }
};

#endif