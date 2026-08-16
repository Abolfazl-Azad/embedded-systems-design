#include <systemc.h>
#include <iostream>
#include <fstream>
#include <vector>
#include <cstdint>
#include "FIRAcc.cpp"

SC_MODULE(FIR_TB)
{
    sc_in<sc_logic> clk;

    // Bus signals
    sc_signal<sc_logic> t_cs;
    sc_signal<sc_lv<16>> t_addr;
    sc_signal<sc_lv<16>> t_in;
    sc_signal<sc_lv<16>> t_out;
    sc_signal<sc_logic> t_wr;
    sc_signal<sc_logic> t_rd;
    sc_signal<sc_logic> t_ready;

    // Interrupt signal
    sc_signal<sc_logic> interrupt;

    // FIFOs
    sc_fifo<int16_t> fifo_in;
    sc_fifo<int16_t> fifo_out;

    // The FIR module
    FIRAcc<16>* fir;

    SC_CTOR(FIR_TB) : fifo_in(600), fifo_out(600)
    {
        fir = new FIRAcc<16>("fir");
        fir->clk(clk);
        fir->t_cs(t_cs);
        fir->t_addr(t_addr);
        fir->t_in(t_in);
        fir->t_out(t_out);
        fir->t_wr(t_wr);
        fir->t_rd(t_rd);
        fir->t_ready(t_ready);
        fir->interrupt(interrupt);
        fir->fifo_in(fifo_in);
        fir->fifo_out(fifo_out);

        SC_THREAD(run_test);
        sensitive << clk;
    }

    void write_reg(uint16_t addr, uint16_t data)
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

    void run_test()
    {
        t_cs = sc_logic_0;
        t_wr = sc_logic_0;
        t_rd = sc_logic_0;
        t_addr = 0;
        t_in = 0;

        // Wait a few cycles
        for(int i = 0; i < 5; i++) wait(clk->posedge_event());

        // 1. Read coefficients from file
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

        std::cout << "Writing " << coeffs.size() << " coefficients to FIR..." << std::endl;
        for (size_t i = 0; i < coeffs.size() && i < 31; i++) {
            write_reg(i + 2, (uint16_t)coeffs[i]);
        }

        // 2. Read samples from file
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
        std::cout << "Loaded " << samples.size() << " samples from noisy.txt" << std::endl;

        std::ofstream out_file("filtered_sim.txt");

        // 3. Process in chunks of 512
        int total_chunks = samples.size() / 512;
        if (samples.size() % 512 != 0) total_chunks++;

        int sample_idx = 0;
        for (int c = 0; c < total_chunks; c++) {
            int chunk_size = 512;
            
            std::cout << "Processing chunk " << c << "/" << total_chunks << std::endl;
            // Fill FIFO
            for (int i = 0; i < chunk_size; i++) {
                int16_t s = (sample_idx < samples.size()) ? samples[sample_idx++] : 0;
                fifo_in.write(s);
            }
            std::cout << "FIFO filled for chunk " << c << std::endl;

            // Start FIR processing
            write_reg(0, 1); // controlReg[0] = 1
            std::cout << "FIR started for chunk " << c << std::endl;

            // Wait for interrupt
            while (interrupt.read() == SC_LOGIC_0) {
                wait(clk->posedge_event());
            }
            std::cout << "FIR interrupted for chunk " << c << std::endl;

            // Drain FIFO and save results
            int drained = 0;
            while (fifo_out.num_available() > 0) {
                int16_t result = fifo_out.read();
                out_file << result << std::endl;
                drained++;
            }
            std::cout << "Drained " << drained << " items from fifo_out." << std::endl;
        }

        out_file.close();
        std::cout << "Filtering completed successfully." << std::endl;
        sc_stop();
    }
};

class FIR_TB_TOP : public sc_module {
public:
    sc_signal<sc_logic> clk;
    FIR_TB* tb;

    SC_CTOR(FIR_TB_TOP) {
        tb = new FIR_TB("tb");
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
    FIR_TB_TOP top("top");
    sc_start();
    return 0;
}
