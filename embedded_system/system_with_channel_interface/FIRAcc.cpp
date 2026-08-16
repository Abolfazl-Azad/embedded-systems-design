#ifndef FIRACC_CPP
#define FIRACC_CPP

#include <systemc.h>
#include <iostream>
#include <cstdint>

template <int N>
SC_MODULE(FIRAcc)
{

    sc_in<sc_logic> clk;

    // Bus Target
    sc_in<sc_logic> t_cs;    
    sc_in<sc_lv<N>> t_addr; 
    sc_in<sc_lv<N>> t_in; 
    sc_out<sc_lv<N>> t_out;
    sc_in<sc_logic> t_wr;
    sc_in<sc_logic> t_rd;
    sc_out<sc_logic> t_ready;

    // Interrupt to PIC
    sc_out<sc_logic> interrupt;

    // FIFO interfaces for Data Input and Output
    sc_port<sc_fifo_in_if<int16_t>> fifo_in;
    sc_port<sc_fifo_out_if<int16_t>> fifo_out;


    // Internal Registers and Memory

    // Offset 0: Control Register (Bit 0: Start)
    sc_lv<16> controlReg;
    // Offset 1: Status Register (Bit 0: Done)
    sc_lv<16> statusReg;
    
    // Offset 2 to 32: Coefficient Registers
    int16_t coefficients[31];

    // Internal buffer for preserving the overlapping samples (past 30 samples)
    int16_t overlap_buffer[30];

    SC_CTOR(FIRAcc)
    {
        controlReg = 0;
        statusReg = 0;

        for (int i = 0; i < 31; ++i) {
            coefficients[i] = 0;
        }

        for (int i = 0; i < 30; ++i) {
            overlap_buffer[i] = 0;
        }

        // Register SC_THREADS
        SC_THREAD(evalConfigReg);
        sensitive << clk;

        SC_THREAD(evalProcessing);
        sensitive << clk;
    }


    // Configuration Register Evaluation Process

    // Handles memory-mapped reads and writes to configure the accelerator
    void evalConfigReg()
    {
        while (true)
        {
            t_ready = sc_logic_1;
            
            // Wait for Chip Select
            do
            {
                wait(clk->posedge_event());
            } while (t_cs != '1');

            t_ready = sc_logic_0;
            t_out = 0;

            if (t_wr == '1') // Write operation
            {
                wait(clk->posedge_event());
                
                int localAddress = t_addr.read().to_uint();
                if (localAddress == 0) 
                {
                    controlReg = t_in;
                }
                else if (localAddress >= 2 && localAddress < 33) 
                {
                    // Write to coefficients
                    coefficients[localAddress - 2] = (int16_t)(t_in.read().to_int());
                }
            }
            else if (t_rd == '1') // Read operation
            {
                int localAddress = t_addr.read().to_uint();
                if (localAddress == 0) 
                {
                    t_out = controlReg;
                }
                else if (localAddress == 1) 
                {
                    t_out = statusReg;
                }
                else if (localAddress >= 2 && localAddress < 33) 
                {
                    t_out = coefficients[localAddress - 2];
                }
            }
            
            t_ready = sc_logic_1;
            
            // Wait for master to de-assert CS to prevent double-writes
            do
            {
                wait(clk->posedge_event());
            } while (t_cs == '1');
        }
    }


    // FIR Processing Process

    // Executes the FIR filter mathematics on a 512-sample chunk
    void evalProcessing()
    {
        while (true)
        {
            interrupt = sc_logic_0;
            
            // 1. IDLE: Wait for start signal
            do
            {
                wait(clk->posedge_event());
            } while (controlReg.to_uint() == 0);

            std::cout << "[FIRAcc] Start processing 512 samples..." << std::endl;

            // 2. ACKNOWLEDGE: Clear start bit, reset status, prepare for chunk
            controlReg = 0;
            statusReg = 0;
            interrupt = sc_logic_0;

            // 3. READ, COMPUTE, and STORE 512 samples
            for (int n = 0; n < 512; ++n)
            {
                // Read next sample from FIFO (blocking read)
                int16_t current_sample = fifo_in->read();

                // Accumulator for MAC operation (64-bit to prevent overflow)
                int64_t acc = 0;

                // Process the 31 taps
                for (int k = 0; k < 31; ++k)
                {
                    int32_t x_val;
                    
                    if (k == 0) {
                        x_val = current_sample;
                    } else {
                        // Use overlap buffer for past values. 
                        x_val = overlap_buffer[30 - k];
                    }

                    acc += (int32_t)x_val * (int32_t)coefficients[k];
                    
                    // Simulate hardware delay for one MAC operation
                    wait(clk->posedge_event());
                }

                // Shift right by 15 for normalization
                acc >>= 15;

                // Saturation logic to fit into 16-bit signed integer
                if (acc > 32767) acc = 32767;
                if (acc < -32768) acc = -32768;

                int16_t final_output = (int16_t)acc;

                // Write the computed result to the output FIFO 
                fifo_out->write(final_output);

                // Update overlap buffer: Shift all elements left by 1
                for (int i = 0; i < 29; ++i) {
                    overlap_buffer[i] = overlap_buffer[i + 1];
                }
                overlap_buffer[29] = current_sample;
            }

            std::cout << "[FIRAcc] Finished 512 samples. Asserting interrupt." << std::endl;

            // 4. DONE: Set status to 1
            statusReg = 1;

            // 5. INTERRUPT: Issue interrupt for one clock cycle
            interrupt = sc_logic_1;
            wait(clk->posedge_event());
            interrupt = sc_logic_0;
            std::cout << "[FIRAcc] Interrupt asserted and cleared." << std::endl;
        }
    }
};

#endif 
