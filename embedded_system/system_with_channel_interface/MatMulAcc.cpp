#include <systemc.h>
#include <iostream>
//#include "Bus.h"
template <int N>
SC_MODULE(MatMulAcc)
{
    const int MAX_SIZE = (1 << 4);
    // mat1 : n*k
    // mat2 : k*m
    // TODO : Change to use one buffer for all
    //int *mat1;   // Offset : 0
    //int *mat2;   // Offset : MAX_SIZE
    //int *outMat; // Offset : 2*MAX_SIZE
    int* buff;

    sc_in<sc_logic> clk;

    // Config port
    sc_in<sc_logic> t_cs;
    sc_in<sc_lv<N>> t_addr;
    sc_in<sc_lv<N>> t_in;
    sc_out<sc_lv<N>> t_out;
    sc_in<sc_logic> t_wr;
    sc_in<sc_logic> t_rd;
    sc_out<sc_logic> t_ready;

    // Interrupt to PIC
    sc_out<sc_logic> interrupt;

    // Signals between DMA and MMA
    sc_in<sc_lv<N>> dmaAddr;
    sc_in<sc_lv<N>> dmaIn;
    sc_out<sc_lv<N>> dmaOut;
    sc_in<sc_logic> dmaWR;
    sc_in<sc_logic> dmaRD;

    // Start
    sc_lv<16> controlReg;
    // Done
    sc_lv<16> statusReg;
    // Matrix size
    sc_lv<16> n, k, m;

    SC_CTOR(MatMulAcc)
    {
        controlReg = 0;
        statusReg = 0;



        //mat1 = new int[MAX_SIZE];
        //mat2 = new int[MAX_SIZE];
        //outMat = new int[MAX_SIZE];
        buff = new int[MAX_SIZE];

        //memset(mat1, 0, sizeof(int) * MAX_SIZE);
        //memset(mat2, 0, sizeof(int) * MAX_SIZE);
        //memset(outMat, 0, sizeof(int) * MAX_SIZE);
        memset(buff, 0, sizeof(int) * MAX_SIZE);


        SC_THREAD(evalConfigReg);
        sensitive << clk;
        SC_THREAD(eval);
        sensitive << clk;
        SC_THREAD(evalMem);
        sensitive << clk;
        SC_THREAD(setMemReady);
        sensitive << t_addr << t_cs << t_rd << t_wr;
    }
    void setMemReady()
    {
        while (true)
        {
            t_ready.write(SC_LOGIC_0);

            // هر سیکل کلاک بررسی کن
            wait(clk->posedge_event());
           // std::cout << "t_cs = " << t_cs<< std::endl;
            if (t_cs.read() == SC_LOGIC_1)
            {
                if (t_wr.read() == SC_LOGIC_1 ||
                    t_rd.read() == SC_LOGIC_1)
                {
                    // اگر می‌خواهی یک سیکل تأخیر داشته باشد
                    wait(clk->posedge_event());

                    t_ready.write(SC_LOGIC_1);
                    std::cout << "t_ready = 1" << std::endl;

                    // اگر فقط یک سیکل Ready می‌خواهی
                    wait(clk->posedge_event());
                    t_ready.write(SC_LOGIC_0);
                }
            }
        }
    }
        //std::cout << "t_ready = "<< t_ready.read()<< ", t_wr =  " << t_wr.read() <<", t_rd = "<< t_rd.read() << std::endl;
    
    void evalConfigReg()
    {
        while (true)
        {
            //cout << "MAX_SIZE = " << MAX_SIZE << endl;
            t_out = 0;
           // t_ready = sc_logic_0;
            // Wait for CS
            do
            {
                //t_ready = sc_logic_0;
                //cout << " t_cs=  " << t_cs << ", t_wr = " << t_wr << ", t_rd = " << t_rd << endl;
                wait(clk->posedge_event());
            } while (t_cs == '0');
            t_out = 0;
           // t_ready = sc_logic_0;
            
            if (t_wr == '1') // Write
            {
                //cout << "mma ..................... t_addr =  " << t_addr.read()<< endl;
                //wait(clk->posedge_event());

                if (t_addr.read() == 0x8000) // Address 0 => control register
                {
                    controlReg = t_in;
                   // cout << "controlReg = " << controlReg << endl;
                }
                else if (t_addr.read() == 0x8001) // Address 1 => n register
                {
                    n = t_in;
                    //cout << "n = " << n << endl;
                }
                else if (t_addr.read() == 0x8002) // Address 2 => k register
                {
                    k = t_in;
                    //cout << "k = " << k << endl;
                }
                else if (t_addr.read() == 0x8003) // Address 3 => m register
                {
                    m = t_in;
                    //cout << "m = " << m << endl;
                }

            }
            else if (t_rd == '1')
            {
                if (t_addr.read() == 0x8000) // Address 0 => control register
                {
                    t_out = controlReg;
                    cout << "reading controlReg = " << controlReg << endl;
                }
                else if (t_addr.read() == 0x8001) // Address 1 => n register
                {
                    t_out = n;
                }
                else if (t_addr.read() == 0x8002) // Address 2 => k register
                {
                    t_out = k;
                }
                else if (t_addr.read() == 0x8003) // Address 3 => m register
                {
                    t_out = m;
                }
                else if (t_addr.read() == 0x8004) // Address 4 => status register
                {
                    t_out = statusReg;
                }
            }

           // t_ready = sc_logic_1;
        }
    }

    void evalMem()
    {
        dmaOut = 0;
        while (true)
        {

            // Wait for clock
            wait(clk->posedge_event());
            int localAddress = dmaAddr.read().to_uint();
            if (dmaRD == '1') // Read operation pending
            {
                // If outMat is addressed, return the data
                //if (localAddress >= 2 * MAX_SIZE && localAddress < 3 * MAX_SIZE)
                //    dmaOut = outMat[localAddress - 2 * MAX_SIZE];
                dmaOut = buff[localAddress];
            }
            else if (dmaWR == '1') // Write operation pending
            {

                //if (localAddress < MAX_SIZE) // Mat1 being addressed
                //    mat1[localAddress] = dmaIn.read().to_int();
                //else if (localAddress >= MAX_SIZE && localAddress < 2 * MAX_SIZE) // Mat2 being addressed
                //    mat2[localAddress - MAX_SIZE] = dmaIn.read().to_int();
                buff[localAddress] = dmaIn.read().to_int();
                cout << std::dec<<"buff[" << localAddress << "] == " << buff[localAddress] << endl;
            }
        }
    }

    void eval()
    {
        while (true)
        {
            interrupt = sc_logic_0;
            // Wait for start
            do
            {
                wait(clk->posedge_event());
                //cout << controlReg.to_uint() << endl;
            } while (controlReg.to_uint() == 0);

            // Set start,done and interrupt to zero
            controlReg = 0;
            statusReg = 0;
            interrupt = sc_logic_0;


            int mat1Size = n.to_uint() * k.to_uint();
            int mat2Size = k.to_uint() * m.to_uint();
            int outMatSize = n.to_uint() * m.to_uint();



            //Debug
            for (int i = 0; i < mat1Size; i++)
            {
                cout << std::dec << "mat1[" << i << "] = " << buff[i] << endl;
            }
            for (int i = 0; i < mat2Size; i++)
            {
                cout << std::dec << "mat2[" << i << "] = " << buff[i + mat1Size] << endl;
            }


            for (int x = 0; x < n.to_uint(); x++)
            {
                for (int y = 0; y < m.to_uint(); y++)
                {
                    int sum = 0;
                    for (int z = 0; z < k.to_uint(); z++)
                    {
                        // MAC operation
                        sum += buff[x * k.to_uint() + z] * buff[mat1Size + m.to_uint() * z + y];
                        cout << std::dec << "buff[ " << x * k.to_uint() + z << " ] = " << buff[x * k.to_uint() + z] << ", buff[ " << mat1Size + m.to_uint() * z + y << "] = " << buff[mat1Size + m.to_uint() * z + y] << endl;
                        cout << std::dec << "sum = " << sum << endl;
                        // Wait a clock, assuming each MAC operation takes one clock to complete.
                        wait(clk->posedge_event());
                    }
                    // Store the result
                    buff[mat1Size + mat2Size + x * m.to_uint() + y] = sum;
                }
            }

            //Debug
            for (int i = 0; i < outMatSize; i++)
            {
                cout << std::dec << "outMat[" << i << "] = " << buff[i + mat1Size + mat2Size] << endl;
            }

            // Set done to one
            statusReg = 1;

            // Issue interrupt for one clock
            interrupt = sc_logic_1;
            wait(clk->posedge_event());
            interrupt = sc_logic_0;
        }
    }
};