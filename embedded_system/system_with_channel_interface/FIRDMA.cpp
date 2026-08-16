#include <systemc.h>
#include <iostream>

#ifndef FIRDMA_H
#define FIRDMA_H

SC_MODULE(FIRDMA)
{
    // Memory-mapped Registers
    sc_lv<16> controlReg;   // Address 0: Config Register [15:12] Count, [11:2] Size, [1] Dir, [0] Start
    sc_lv<16> statusReg;    // Address 1: Bit 0 = Done
    sc_lv<16> baseAddress;  // Address 2: Base address in memory

    sc_in<sc_logic> clk;

    // Initiator port for accessing main memory
    sc_out<sc_lv<16>> i_addr;
    sc_in<sc_lv<16>> i_in;
    sc_out<sc_lv<16>> i_out;
    sc_out<sc_logic> i_wr;
    sc_out<sc_logic> i_rd;
    sc_in<sc_logic> i_ready;

    // Target port for configuration by CPU
    sc_in<sc_logic> t_cs;
    sc_in<sc_lv<16>> t_addr;
    sc_in<sc_lv<16>> t_in;
    sc_out<sc_lv<16>> t_out;
    sc_in<sc_logic> t_wr;
    sc_in<sc_logic> t_rd;
    sc_out<sc_logic> t_ready;

    // FIFO interfaces to FIR Accelerator
    sc_port<sc_fifo_out_if<int16_t>> fifo_out; // DMA -> FIR
    sc_port<sc_fifo_in_if<int16_t>> fifo_in;   // FIR -> DMA

    // Interrupt to PIC
    sc_out<sc_logic> interrupt;

    SC_CTOR(FIRDMA)
    {
        SC_THREAD(eval);
        sensitive << clk;

        SC_THREAD(evalConf);
        sensitive << clk;
    }

    void evalConf()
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

            if (t_wr == '1')
            {
                wait(clk->posedge_event());
                uint16_t addr = t_addr.read().to_uint();
                if (addr == 0)      controlReg = t_in;
                else if (addr == 1) statusReg = t_in;
                else if (addr == 2) baseAddress = t_in;
            }
            else if (t_rd == '1')
            {
                uint16_t addr = t_addr.read().to_uint();
                if (addr == 0)      t_out = controlReg;
                else if (addr == 1) t_out = statusReg;
                else if (addr == 2) t_out = baseAddress;
            }
             
            t_ready = sc_logic_1;
            
            // Wait for master to de-assert CS to prevent double-writes
            do
            {
                wait(clk->posedge_event());
            } while (t_cs == '1');
        }
    }

    void eval()
    {
        controlReg = 0;
        statusReg = 0;
        interrupt = sc_logic_0;
        i_addr = 0;
        i_out = 0;
        i_rd = sc_logic_0;
        i_wr = sc_logic_0;

        while (true)
        {
            // Wait for start bit (Bit 0 of controlReg)
            do
            {
                wait(clk->posedge_event());
            } while (controlReg[0] == '0');

            // Clear start bit, reset status, and drop interrupt
            controlReg[0] = sc_logic_0;
            statusReg = 0;
            interrupt = sc_logic_0;

            i_addr = 0;
            i_out = 0;
            i_rd = sc_logic_0;
            i_wr = sc_logic_0;

            uint16_t control_val = controlReg.to_uint();
            bool is_fir_to_mem = (control_val & 0x0002) != 0; // Bit 1
            
            // Extract Burst Size from bits [11:2] (10 bits)
            uint16_t size = (control_val >> 2) & 0x03FF;
            
            // Extract Burst Count from bits [15:12] (4 bits)
            uint16_t count = (control_val >> 12) & 0x000F;
            
            uint16_t start_addr = baseAddress.to_uint();

            for (uint16_t c = 0; c < count; ++c)
            {
                for (uint16_t s = 0; s < size; ++s)
                {
                    uint16_t current_addr = start_addr + (c * size) + s;

                    if (!is_fir_to_mem) 
                    {
                        // Direction: Memory -> FIR (Read Memory, Write FIFO)
                        i_addr = current_addr;
                        i_wr = sc_logic_0;
                        i_rd = sc_logic_1;

                        // Wait for memory to be ready
                        do
                        {
                            wait(clk->posedge_event());
                        } while (i_ready != '1');

                        i_rd = sc_logic_0; // clear read signal
                        
                        // Extract data
                        int16_t data = (int16_t)i_in.read().to_int();

                        // Write to FIR FIFO (blocking)
                        fifo_out->write(data); 
                        wait(clk->posedge_event());
                    }
                    else 
                    {
                        // Direction: FIR -> Memory (Read FIFO, Write Memory)
                        // Read from FIR FIFO (blocking)
                        int16_t data = fifo_in->read();

                        i_addr = current_addr;
                        i_out = data;
                        i_wr = sc_logic_1;
                        i_rd = sc_logic_0;

                        // Wait for memory to be ready
                        do
                        {
                            wait(clk->posedge_event());
                        } while (i_ready != '1');

                        i_wr = sc_logic_0; // clear write signal
                        wait(clk->posedge_event());
                    }
                }
            }

            // Operation complete. Set Done status.
            statusReg[0] = sc_logic_1;

            // Issue interrupt for one clock cycle
            interrupt = sc_logic_1;
            wait(clk->posedge_event());
            std::cout << "[FIRDMA] Interrupt Asserted: Transfer Complete." << std::endl;
            interrupt = sc_logic_0;
        }
    }
};

#endif
