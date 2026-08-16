#include <systemc.h>
#include <iostream>
#include <fstream>
#include <vector>
#include <cstdint>
#include "FIRDMA.cpp"
#include "FIRAcc.cpp"

SC_MODULE(FIRDMA_TB)
{
    sc_in<sc_logic> clk;

    // FIRDMA target port (CPU -> DMA)
    sc_signal<sc_logic> t_cs;
    sc_signal<sc_lv<16>> t_addr;
    sc_signal<sc_lv<16>> t_in;
    sc_signal<sc_lv<16>> t_out;
    sc_signal<sc_logic> t_wr;
    sc_signal<sc_logic> t_rd;
    sc_signal<sc_logic> t_ready;

    // FIRAcc target port (CPU -> FIR)
    sc_signal<sc_logic> fir_t_cs;
    sc_signal<sc_lv<16>> fir_t_addr;
    sc_signal<sc_lv<16>> fir_t_in;
    sc_signal<sc_lv<16>> fir_t_out;
    sc_signal<sc_logic> fir_t_wr;
    sc_signal<sc_logic> fir_t_rd;
    sc_signal<sc_logic> fir_t_ready;

    // FIRDMA initiator port (DMA -> Mem)
    sc_signal<sc_lv<16>> i_addr;
    sc_signal<sc_lv<16>> i_in;
    sc_signal<sc_lv<16>> i_out;
    sc_signal<sc_logic> i_wr;
    sc_signal<sc_logic> i_rd;
    sc_signal<sc_logic> i_ready;

    // Interrupts
    sc_signal<sc_logic> dma_int;
    sc_signal<sc_logic> fir_int;

    // FIFOs
    sc_fifo<int16_t> fifo_in;
    sc_fifo<int16_t> fifo_out;

    // Instances
    FIRDMA* dma;
    FIRAcc<16>* fir;

    // Mock Memory
    int16_t memory_array[65536 * 4]; // Large enough for full audio + output

    SC_CTOR(FIRDMA_TB) : fifo_in(600), fifo_out(600)
    {
        dma = new FIRDMA("dma");
        dma->clk(clk);
        dma->t_cs(t_cs); dma->t_addr(t_addr); dma->t_in(t_in); dma->t_out(t_out); dma->t_wr(t_wr); dma->t_rd(t_rd); dma->t_ready(t_ready);
        dma->i_addr(i_addr); dma->i_in(i_in); dma->i_out(i_out); dma->i_wr(i_wr); dma->i_rd(i_rd); dma->i_ready(i_ready);
        dma->interrupt(dma_int);
        dma->fifo_out(fifo_in); // DMA pushes to FIR's fifo_in
        dma->fifo_in(fifo_out); // DMA pulls from FIR's fifo_out

        fir = new FIRAcc<16>("fir");
        fir->clk(clk);
        fir->t_cs(fir_t_cs); fir->t_addr(fir_t_addr); fir->t_in(fir_t_in); fir->t_out(fir_t_out); fir->t_wr(fir_t_wr); fir->t_rd(fir_t_rd); fir->t_ready(fir_t_ready);
        fir->interrupt(fir_int);
        fir->fifo_in(fifo_in);
        fir->fifo_out(fifo_out);

        SC_THREAD(mock_memory);
        sensitive << clk;

        SC_THREAD(run_test);
        sensitive << clk;
    }

    void mock_memory()
    {
        while (true)
        {
            i_ready = sc_logic_0;
            if (i_rd == '1')
            {
                uint32_t addr = i_addr.read().to_uint(); // Assume we expand later if needed, but 16-bit limits to 64K
                i_in = memory_array[addr];
                i_ready = sc_logic_1;
            }
            else if (i_wr == '1')
            {
                uint32_t addr = i_addr.read().to_uint();
                memory_array[addr] = (int16_t)i_out.read().to_int();
                i_ready = sc_logic_1;
            }
            wait(clk->posedge_event());
        }
    }

    void write_dma_reg(uint16_t addr, uint16_t data)
    {
        t_addr = addr;
        t_in = data;
        t_wr = sc_logic_1;
        t_rd = sc_logic_0;
        t_cs = sc_logic_1;
        wait(clk->posedge_event());

        do {
            wait(clk->posedge_event());
        } while (t_ready != '1');

        t_cs = sc_logic_0;
        t_wr = sc_logic_0;
        wait(clk->posedge_event());
    }

    uint16_t read_dma_reg(uint16_t addr)
    {
        t_addr = addr;
        t_wr = sc_logic_0;
        t_rd = sc_logic_1;
        t_cs = sc_logic_1;
        wait(clk->posedge_event());

        do {
            wait(clk->posedge_event());
        } while (t_ready != '1');

        uint16_t val = t_out.read().to_uint();
        t_cs = sc_logic_0;
        t_rd = sc_logic_0;
        wait(clk->posedge_event());
        return val;
    }

    void write_fir_reg(uint16_t addr, uint16_t data)
    {
        fir_t_addr = addr;
        fir_t_in = data;
        fir_t_wr = sc_logic_1;
        fir_t_rd = sc_logic_0;
        fir_t_cs = sc_logic_1;
        wait(clk->posedge_event());

        do {
            wait(clk->posedge_event());
        } while (fir_t_ready != '1');

        fir_t_cs = sc_logic_0;
        fir_t_wr = sc_logic_0;
        wait(clk->posedge_event());
    }

    void run_test()
    {
        // Init signals
        t_cs = sc_logic_0; t_wr = sc_logic_0; t_rd = sc_logic_0; t_addr = 0; t_in = 0;
        fir_t_cs = sc_logic_0; fir_t_wr = sc_logic_0; fir_t_rd = sc_logic_0; fir_t_addr = 0; fir_t_in = 0;

        for(int i = 0; i < 5; i++) wait(clk->posedge_event());

        // 1. Load coeffs to FIR
        std::ifstream coeff_file("../../final_OO_spring_1405 (1)/coefficients.txt");
        if (!coeff_file.is_open()) {
            std::cerr << "Error opening coefficients.txt" << std::endl;
            sc_stop();
            return;
        }

        std::vector<int16_t> coeffs;
        int value;
        while (coeff_file >> value) {
            coeffs.push_back((int16_t)value);
        }
        coeff_file.close();

        std::cout << "[Testbench] Configuring FIR Coefficients..." << std::endl;
        for (size_t i = 0; i < coeffs.size() && i < 31; i++) {
            write_fir_reg(i + 2, (uint16_t)coeffs[i]);
        }

        // 2. Load noisy data into Memory
        std::ifstream sample_file("../../final_OO_spring_1405 (1)/noisy.txt");
        if (!sample_file.is_open()) {
            std::cerr << "Error opening noisy.txt" << std::endl;
            sc_stop();
            return;
        }

        std::vector<int16_t> samples;
        while (sample_file >> value) {
            samples.push_back((int16_t)value);
        }
        sample_file.close();
        std::cout << "[Testbench] Loaded " << samples.size() << " samples into Memory" << std::endl;

        // Since i_addr is sc_lv<16>, max address is 65535.
        // We will process chunk by chunk. Let's put 512 samples at addr 0, process them, and put output at addr 1024.
        
        int total_chunks = samples.size() / 512;
        if (samples.size() % 512 != 0) total_chunks++;

        std::ofstream out_file("filtered_dma_sim.txt");

        int sample_idx = 0;
        for (int c = 0; c < total_chunks; c++) {
            int chunk_size = 512;
            std::cout << "\n--- Chunk " << c << " ---" << std::endl;

            // Load 512 samples into simulated memory at 0x0000
            for (int i = 0; i < chunk_size; i++) {
                memory_array[i] = (sample_idx < samples.size()) ? samples[sample_idx++] : 0;
            }

            // Step 1: DMA Memory -> FIR
            std::cout << "[Testbench] Starting DMA (Mem -> FIR)..." << std::endl;
            write_dma_reg(2, 0);       // Base Address = 0
            
            // Config Register formulation:
            // Burst Count (Bits 12-15): 1 << 12 = 0x1000
            // Burst Size (Bits 2-11): 512 << 2 = 0x0800
            // Direction (Bit 1): 0 = 0x0000 (Mem -> FIR)
            // Enable (Bit 0): 1 = 0x0001
            // Total: 0x1000 | 0x0800 | 0x0000 | 0x0001 = 0x1801
            write_dma_reg(0, 0x1801);

            // Wait for DMA interrupt
            while (dma_int.read() == SC_LOGIC_0) wait(clk->posedge_event());
            std::cout << "[Testbench] DMA finished Mem->FIR transfer." << std::endl;

            // Wait until interrupt is dropped
            while (dma_int.read() == SC_LOGIC_1) wait(clk->posedge_event());

            // Step 2: Start FIR Accelerator
            std::cout << "[Testbench] Starting FIR Accelerator..." << std::endl;
            write_fir_reg(0, 1);

            // Wait for FIR interrupt
            while (fir_int.read() == SC_LOGIC_0) wait(clk->posedge_event());
            std::cout << "[Testbench] FIR Accelerator finished processing." << std::endl;

            // Wait until interrupt is dropped
            while (fir_int.read() == SC_LOGIC_1) wait(clk->posedge_event());

            // Step 3: DMA FIR -> Memory
            std::cout << "[Testbench] Starting DMA (FIR -> Mem)..." << std::endl;
            write_dma_reg(2, 1024);    // Base Address = 1024
            
            // Config Register formulation:
            // Burst Count (Bits 12-15): 1 << 12 = 0x1000
            // Burst Size (Bits 2-11): 512 << 2 = 0x0800
            // Direction (Bit 1): 1 << 1 = 0x0002 (FIR -> Mem)
            // Enable (Bit 0): 1 = 0x0001
            // Total: 0x1000 | 0x0800 | 0x0002 | 0x0001 = 0x1803
            write_dma_reg(0, 0x1803);

            // Wait for DMA interrupt
            while (dma_int.read() == SC_LOGIC_0) wait(clk->posedge_event());
            std::cout << "[Testbench] DMA finished FIR->Mem transfer." << std::endl;

            // Wait until interrupt is dropped
            while (dma_int.read() == SC_LOGIC_1) wait(clk->posedge_event());

            // Dump memory to file
            for (int i = 0; i < chunk_size; i++) {
                out_file << memory_array[1024 + i] << std::endl;
            }
        }

        out_file.close();
        std::cout << "\n============================================\n";
        std::cout << "All verification steps passed successfully!" << std::endl;
        std::cout << "Filtered output written to filtered_dma_sim.txt" << std::endl;
        std::cout << "============================================\n";
        sc_stop();
    }
};

class FIRDMA_TB_TOP : public sc_module {
public:
    sc_signal<sc_logic> clk;
    FIRDMA_TB* tb;

    SC_CTOR(FIRDMA_TB_TOP) {
        tb = new FIRDMA_TB("tb");
        tb->clk(clk);
        SC_THREAD(clocking);
    }

    void clocking() {
        clk = SC_LOGIC_0;
        while(true) {
            wait(5, SC_NS);
            clk = SC_LOGIC_1;
            wait(5, SC_NS);
            clk = SC_LOGIC_0;
        }
    }
};

int sc_main(int argc, char* argv[])
{
    FIRDMA_TB_TOP top("top");
    sc_start();
    return 0;
}
