#include <systemc.h>
#include <iostream>
#include "Memory.h"
#include "DMA.cpp"
#include "MatMulAcc.cpp"
#include "processorWithPIC.h"
#include "PIC.h"
#include "FIRDMA.cpp"
#include "FIRAcc.cpp"
#include "SayacInterface.h"

#include "busChannel.h"
#include "Transactor.h"
#include "SlaveTransactor.h"

#define NumberOfTargets 6
#define NumberOfInitiators 3
template <int N>
SC_MODULE(EmbeddedSystem)
{
public:
    sc_in<sc_logic> clk;

    MatMulAcc<N> *mma;
    DMA *dma;
    Memory<N> *memory;
    processorWithPIC<N> *dp;
    PIC<N, 4>* pic;
    FIRDMA *firDma;
    FIRAcc<N> *firAcc;
    SayacInterface* sayac;

    Transactor* cpuTransactor;
    Transactor* dmaMasterTransactor;
    Transactor* firDmaMasterTransactor;
    busChannel* bus;
    SlaveTransactor* memTransactor;
    SlaveTransactor* mmaTransactor;
    SlaveTransactor* dmaSlaveTransactor;
    SlaveTransactor* picTransactor;
    SlaveTransactor* firDmaTransactor;
    SlaveTransactor* firTransactor;


    sc_signal<sc_lv<N>> i_addr[NumberOfInitiators];
    sc_signal<sc_lv<N>> i_in[NumberOfInitiators];
    sc_signal<sc_lv<N>> i_out[NumberOfInitiators];
    sc_signal<sc_logic> i_wr[NumberOfInitiators];
    sc_signal<sc_logic> i_rd[NumberOfInitiators];
    sc_signal<sc_logic> i_ready[NumberOfInitiators];

    sc_signal<sc_logic> t_cs[NumberOfTargets];
    sc_signal<sc_lv<N>> t_addr[NumberOfTargets];
    sc_signal<sc_lv<N>> t_in[NumberOfTargets];
    sc_signal<sc_lv<N>> t_out[NumberOfTargets];
    sc_signal<sc_logic> t_wr[NumberOfTargets];
    sc_signal<sc_logic> t_rd[NumberOfTargets];
    sc_signal<sc_logic> t_ready[NumberOfTargets];

    // MMA to DMA signals
    sc_signal<sc_lv<N>> dmammaAddr;
    sc_signal<sc_lv<N>> dmammaIn;
    sc_signal<sc_lv<N>> dmammaOut;
    sc_signal<sc_logic> dmammaWR;
    sc_signal<sc_logic> dmammaRD;

    // FIRDMA to FIR signals
    sc_fifo<int16_t> *fir_fifo_in;
    sc_fifo<int16_t> *fir_fifo_out;

    // PIC signals
    sc_signal<sc_logic> dmaInterrupt;
    sc_signal<sc_logic> mmaInterrupt;
    sc_signal<sc_logic> firDmaInterrupt;
    sc_signal<sc_logic> firInterrupt;
    sc_signal<sc_logic> INTA_bar;
    sc_signal<sc_logic> INT;
   
    SC_CTOR(EmbeddedSystem)
    {
        fir_fifo_in = new sc_fifo<int16_t>(512);
        fir_fifo_out = new sc_fifo<int16_t>(512);
        bus = new busChannel("bus_channel");
        
        // Instantiate modules
        // 0 -> cpu
        dp = new processorWithPIC<N>("CPU");
        dp->clk(clk);
        dp->i_addr(i_addr[0]);
        dp->i_in(i_in[0]);
        dp->i_out(i_out[0]);
        dp->i_wr(i_wr[0]);
        dp->i_rd(i_rd[0]);
        dp->i_ready(i_ready[0]);
        dp->INT(INT);
        dp->INTA_bar(INTA_bar);

        //cpu transactor
        cpuTransactor = new Transactor("cpuTransactor");
        cpuTransactor->bus(*bus);
        cpuTransactor->addrBus(i_addr[0]);
        cpuTransactor->dataBusOut(i_out[0]);
        cpuTransactor->dataBus(i_in[0]);
        cpuTransactor->readMem(i_rd[0]);
        cpuTransactor->writeMem(i_wr[0]);
        cpuTransactor->memReady(i_ready[0]);
        cpuTransactor->masterID = 0;


        //mem -> #2
        memory = new Memory<N>("mem");
        memory->clk(clk);
        memory->t_cs(t_cs[2]);
        memory->t_addr(t_addr[2]);
        memory->t_in(t_in[2]);
        memory->t_out(t_out[2]);
        memory->t_wr(t_wr[2]);
        memory->t_rd(t_rd[2]);
        memory->t_ready(t_ready[2]);
        //mem transactor
        memTransactor = new SlaveTransactor("memTransactor");
        memTransactor->bus_port(*bus);
        memTransactor->cs(t_cs[2]);
        memTransactor->addrBus(t_addr[2]);
        memTransactor->writeData(t_in[2]);
        memTransactor->readMem(t_rd[2]);
        memTransactor->writeMem(t_wr[2]);
        memTransactor->dataBus(t_out[2]);
        memTransactor->memReady(t_ready[2]);
        memTransactor->slaveID = 2;



        // MMA -> 0
        mma = new MatMulAcc<N>("mma");
        mma->clk(clk);
        mma->dmaAddr(dmammaAddr);
        mma->dmaIn(dmammaIn);
        mma->dmaOut(dmammaOut);
        mma->dmaWR(dmammaWR);
        mma->dmaRD(dmammaRD);
        mma->interrupt(mmaInterrupt);

        mma->t_cs(t_cs[0]);
        mma->t_addr(t_addr[0]);
        mma->t_in(t_in[0]);
        mma->t_out(t_out[0]);
        mma->t_wr(t_wr[0]);
        mma->t_rd(t_rd[0]);
        mma->t_ready(t_ready[0]);

        //mma transactor
        mmaTransactor = new SlaveTransactor("mmaTransactor");
        mmaTransactor->bus_port(*bus);
        mmaTransactor->cs(t_cs[0]);
        mmaTransactor->addrBus(t_addr[0]);
        mmaTransactor->writeData(t_in[0]);
        mmaTransactor->readMem(t_rd[0]);
        mmaTransactor->writeMem(t_wr[0]);
        mmaTransactor->dataBus(t_out[0]);
        mmaTransactor->memReady(t_ready[0]);
        mmaTransactor->slaveID = 0;

        // DMA -> 1
        dma = new DMA("dma");
        dma->clk(clk);
        dma->mmaAddr(dmammaAddr);
        dma->mmaIn(dmammaIn);
        dma->mmaOut(dmammaOut);
        dma->mmaWR(dmammaWR);
        dma->mmaRD(dmammaRD);
        dma->interrupt(dmaInterrupt);

        dma->i_addr(i_addr[1]);
        dma->i_in(i_in[1]);
        dma->i_out(i_out[1]);
        dma->i_wr(i_wr[1]);
        dma->i_rd(i_rd[1]);
        dma->i_ready(i_ready[1]);

        dma->t_cs(t_cs[1]);
        dma->t_addr(t_addr[1]);
        dma->t_in(t_in[1]);
        dma->t_out(t_out[1]);
        dma->t_wr(t_wr[1]);
        dma->t_rd(t_rd[1]);
        dma->t_ready(t_ready[1]);

        //mma master side transactor
        dmaMasterTransactor = new Transactor("dmaMasterTransactor");
        dmaMasterTransactor->bus(*bus);
        dmaMasterTransactor->addrBus(i_addr[1]);
        dmaMasterTransactor->dataBusOut(i_out[1]);
        dmaMasterTransactor->dataBus(i_in[1]);
        dmaMasterTransactor->readMem(i_rd[1]);
        dmaMasterTransactor->writeMem(i_wr[1]);
        dmaMasterTransactor->memReady(i_ready[1]);
        dmaMasterTransactor->masterID = 1;

        //mma slave side transactor
        dmaSlaveTransactor = new SlaveTransactor("dmaSlaveTransactor");
        dmaSlaveTransactor->bus_port(*bus);
        dmaSlaveTransactor->cs(t_cs[1]);
        dmaSlaveTransactor->addrBus(t_addr[1]);
        dmaSlaveTransactor->writeData(t_in[1]);
        dmaSlaveTransactor->readMem(t_rd[1]);
        dmaSlaveTransactor->writeMem(t_wr[1]);
        dmaSlaveTransactor->dataBus(t_out[1]);
        dmaSlaveTransactor->memReady(t_ready[1]);
        dmaSlaveTransactor->slaveID = 1;

        //pic -> 3
        pic = new PIC<N, 4>("pic_module");
        pic->clk(clk);
        pic->INTA_bar(INTA_bar);
        pic->INT(INT);
        pic->interrupts[0](dmaInterrupt);
        pic->interrupts[1](mmaInterrupt);
        pic->interrupts[2](firDmaInterrupt);
        pic->interrupts[3](firInterrupt);

        pic->t_cs(t_cs[3]);
        pic->t_addr(t_addr[3]);
        pic->t_in(t_in[3]);
        pic->t_out(t_out[3]);
        pic->t_wr(t_wr[3]);
        pic->t_rd(t_rd[3]);
        pic->t_ready(t_ready[3]);

        //pic transactor
        /*
        sayac = new SayacInterface("Sayac");
        sayac->clk(clk);
        sayac->i_addr(i_addr[0]);
        sayac->i_in(i_in[0]);
        sayac->i_out(i_out[0]);
        sayac->i_wr(i_wr[0]);
        sayac->i_rd(i_rd[0]);
        sayac->i_ready(i_ready[0]);
        sayac->INT(INT);
        sayac->INTA_bar(INTA_bar);
        */

        picTransactor = new SlaveTransactor("PICTransactor");
        picTransactor->bus_port(*bus);
        picTransactor->cs(t_cs[3]);
        picTransactor->addrBus(t_addr[3]);
        picTransactor->writeData(t_in[3]);
        picTransactor->readMem(t_rd[3]);
        picTransactor->writeMem(t_wr[3]);
        picTransactor->dataBus(t_out[3]);
        picTransactor->memReady(t_ready[3]);
        picTransactor->slaveID = 3;

        // FIRDMA -> 4 (Slave), Master 2
        firDma = new FIRDMA("firDma_module");
        firDma->clk(clk);
        firDma->fifo_in(*fir_fifo_out); // DMA pulls from FIR's out
        firDma->fifo_out(*fir_fifo_in); // DMA pushes to FIR's in
        firDma->interrupt(firDmaInterrupt);

        // FIRDMA Slave Interface
        firDma->t_cs(t_cs[4]);
        firDma->t_addr(t_addr[4]);
        firDma->t_in(t_in[4]);
        firDma->t_out(t_out[4]);
        firDma->t_wr(t_wr[4]);
        firDma->t_rd(t_rd[4]);
        firDma->t_ready(t_ready[4]);

        firDmaTransactor = new SlaveTransactor("firDmaTransactor");
        firDmaTransactor->bus_port(*bus);
        firDmaTransactor->cs(t_cs[4]);
        firDmaTransactor->addrBus(t_addr[4]);
        firDmaTransactor->writeData(t_in[4]);
        firDmaTransactor->readMem(t_rd[4]);
        firDmaTransactor->writeMem(t_wr[4]);
        firDmaTransactor->dataBus(t_out[4]);
        firDmaTransactor->memReady(t_ready[4]);
        firDmaTransactor->slaveID = 4;

        // FIRDMA Master Interface
        firDma->i_addr(i_addr[2]);
        firDma->i_in(i_in[2]);
        firDma->i_out(i_out[2]);
        firDma->i_wr(i_wr[2]);
        firDma->i_rd(i_rd[2]);
        firDma->i_ready(i_ready[2]);

        firDmaMasterTransactor = new Transactor("firDmaMasterTransactor");
        firDmaMasterTransactor->bus(*bus);
        firDmaMasterTransactor->addrBus(i_addr[2]);
        firDmaMasterTransactor->dataBusOut(i_out[2]);
        firDmaMasterTransactor->dataBus(i_in[2]);
        firDmaMasterTransactor->readMem(i_rd[2]);
        firDmaMasterTransactor->writeMem(i_wr[2]);
        firDmaMasterTransactor->memReady(i_ready[2]);
        firDmaMasterTransactor->masterID = 2;

        
        // FIR -> 5
        firAcc = new FIRAcc<N>("fir_module");
        firAcc->clk(clk);
        firAcc->fifo_in(*fir_fifo_in);
        firAcc->fifo_out(*fir_fifo_out);
        firAcc->interrupt(firInterrupt);

        // FIR Slave interface for coefficients
        firAcc->t_cs(t_cs[5]);
        firAcc->t_addr(t_addr[5]);
        firAcc->t_in(t_in[5]);
        firAcc->t_out(t_out[5]);
        firAcc->t_wr(t_wr[5]);
        firAcc->t_rd(t_rd[5]);
        firAcc->t_ready(t_ready[5]);

        firTransactor = new SlaveTransactor("firTransactor");
        firTransactor->bus_port(*bus);
        firTransactor->cs(t_cs[5]);
        firTransactor->addrBus(t_addr[5]);
        firTransactor->writeData(t_in[5]);
        firTransactor->readMem(t_rd[5]);
        firTransactor->writeMem(t_wr[5]);
        firTransactor->dataBus(t_out[5]);
        firTransactor->memReady(t_ready[5]);
        firTransactor->slaveID = 5;

    }
};
