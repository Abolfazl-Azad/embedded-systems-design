#include <systemc.h>
#include <iostream>
#include <fstream>
#include <string>
//#include "Bus.h"

template <int N>
SC_MODULE(DummyProcessor)
{
    sc_in<sc_logic> clk;
    

    sc_out<sc_lv<16>> i_addr;  
    sc_in<sc_lv<16>> i_in;    
    sc_out<sc_lv<16>> i_out; 
    sc_out<sc_logic> i_wr; 
    sc_out<sc_logic> i_rd;  
    sc_in<sc_logic> i_ready;
    //interrupts
    sc_in<sc_logic> intr_DMA;
    sc_in<sc_logic> intr_MMA;
    sc_signal<sc_logic>  intr_pending;
    

    SC_CTOR(DummyProcessor)
	{
		SC_THREAD(doCPUStuff);
		sensitive << clk;
	}

    void readFromBus(uint16_t address, sc_lv<16>& result)
    {
        i_addr = address;
        i_rd = sc_logic_1;
        i_wr = sc_logic_0;
        i_out = 0;

        cout << "[DummyProcessor] read From Bus, address = " << address << endl;

        wait(clk->posedge_event());
        do {
            wait(clk->posedge_event());
        } while (i_ready != '1');

        result = i_in.read();
        cout << "[DummyProcessor] i_ready is ready. Read value = " << result << endl;
        cout << "----------------------------------------------------" << endl << endl;

        i_rd = sc_logic_0;
        i_addr = 0;
    }


    void writeToBus(uint16_t address,uint16_t value)
    {
        
        i_addr = address;
        i_out  = value;
        i_wr = sc_logic_1;
        cout << "[DummyProcessor] write To Bus , address =  "<< address << ", value = "<< value << endl;
        //wait(SC_ZERO_TIME);
        
        i_rd = sc_logic_0;


        wait(clk->posedge_event());
        do
        {
            wait(clk->posedge_event());
        }while(i_ready != '1');
        cout << "[DummyProcessor] i_ready is ready."  << endl;
        cout << "----------------------------------------------------" << endl << endl;
        i_rd = sc_logic_0;
         i_wr = sc_logic_0;
        i_out  = 0;
        i_addr = 0;

    }

    void doCPUStuff()
    {
        i_rd = sc_logic_0;
        i_wr = sc_logic_0;
        i_out = 0;
        i_addr = 0;

        for (int i = 0;i < 5;i++)
            wait(clk->posedge_event());

        //MMA conf.
        wait(clk->posedge_event());
        writeToBus(0x8000 + 1, 4);

        wait(clk->posedge_event());
        writeToBus(0x8000 + 2, 5);

        wait(clk->posedge_event());
        writeToBus(0x8000 + 3, 3);

        ////DMA conf.
        wait(clk->posedge_event());
        writeToBus(0x8008 + 1, 0);

        wait(clk->posedge_event());
        writeToBus(0x8008 + 2, 0);

        wait(clk->posedge_event());
        writeToBus(0x8008 + 3, 35);

        wait(clk->posedge_event());
        writeToBus(0x8008 + 0, 0b0000000000000011);


        wait(intr_DMA.posedge_event());

        std::cout << "DMA interrupt received." << std::endl;
        std::cout << "MMA is started." << std::endl;

        // MMA start
        wait(clk->posedge_event());
        writeToBus(0x8000 + 0, 0b0000000000000011);

        wait(intr_MMA.posedge_event());

        std::cout << "MMA (mem to acc.) Interrupt received." << std::endl;



        ////DMA conf.
        wait(clk->posedge_event());
        writeToBus(0x8008 + 1, 35);

        wait(clk->posedge_event());
        writeToBus(0x8008 + 2, 35);

        wait(clk->posedge_event());
        writeToBus(0x8008 + 3, 12);

        wait(clk->posedge_event());
        writeToBus(0x8008 + 0, 0b0000000000000101);

        wait(intr_DMA.posedge_event());

        std::cout << "MMA interrupt received." << std::endl;

        ////MMA conf.
        wait(clk->posedge_event());
        writeToBus(0x8000 + 1, 4);

        wait(clk->posedge_event());
        writeToBus(0x8000 + 2, 3);

        wait(clk->posedge_event());
        writeToBus(0x8000 + 3, 2);


        //DMA conf.
        wait(clk->posedge_event());
        writeToBus(0x8008 + 1, 35);

        wait(clk->posedge_event());
        writeToBus(0x8008 + 2, 0);

        wait(clk->posedge_event());
        writeToBus(0x8008 + 3, 18);

        wait(clk->posedge_event());
        writeToBus(0x8008 + 0, 0b0000000000000011);


        wait(intr_DMA.posedge_event());

        std::cout << "DMA (mem to acc. 2) interrupt received." << std::endl;


        // MMA start
        wait(clk->posedge_event());
        writeToBus(0x8000 + 0, 0b0000000000000011);

        wait(intr_MMA.posedge_event());

        std::cout << "Task FINISHED." << std::endl;


        /*         std::cout << "MMA write." << std::endl;*/

                 //std::cout << "Interrupt serviced." << std::endl;

                 //std::cout << sc_time_stamp() << " Waiting for DMA interrupt..." << std::endl;

                 //wait(intr_DMA->posedge_event());

                 //std::cout << sc_time_stamp() << " DMA interrupt received!" << std::endl;

                 //std::cout << "DMA Interrupt received." << std::endl;

                 //wait(clk->posedge_event());
                 //writeToBus(0x8000 + 0, 0b0000000000000011);

                 //std::cout << "Interrupt serviced." << std::endl;
               //  wait(intr_DMA->posedge_event());
                // cout << "intr_DMA is issued." << endl;
                // for(int i=0;i<11;i++)
                // wait(clk->posedge_event());
                // writeToBus(0x0050,0);




    }

};