
// ---------------------- Transactor.cpp ----------------------
#include "Transactor.h"

//template<int N>
void Transactor::transactor_process() {
    dataBus = 0;
    while (true) {
        
        wait();
        memReady.write(SC_LOGIC_0);

        sc_lv<16> addr = addrBus.read();
        sc_lv<16> writeData = dataBusOut.read();
        sc_lv<16> readValue;
        //sc_lv<16> readData;
        //if(false) std::cout << "[Transactor] writeMem =  " << writeMem.read() << std::endl;
        if (writeMem.read() == SC_LOGIC_1 || readMem.read() == SC_LOGIC_1) {
            if(false) std::cout << "[Transactor] Sending MM request by [ " << masterID << " ] : addr=" << addr << ", data=" << writeData << std::endl;
            bus->masterMMreq(addr, writeData, readValue, masterID, readMem.read(), writeMem.read());

            dataBus.write(readValue);
            //dataBus = readData;
            //cout << "" << endl;
            wait(SC_ZERO_TIME);
            if(false) cout<<" readValue by master [ "<< masterID <<" ] = " << readValue << endl;
            if(false) cout<<" dataBus by master [ "<< masterID <<" ] = " << dataBus << endl;
            if(false) std::cout
                << "Transactor write "
                << readValue
                << " time="
                << sc_time_stamp()
                << std::endl;
            if(false) std::cout << "[Transactor] End of masterMMreq." << std::endl;
            
            memReady.write(SC_LOGIC_1);
        }
    }
}

// Explicit instantiation
//template class Transactor<16>;
// because of
// template<int N>
// SC_MODULE(Transactor) {