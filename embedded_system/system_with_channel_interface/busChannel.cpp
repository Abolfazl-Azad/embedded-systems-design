// ---------------------- busChannel.cpp ----------------------
#include "busChannel.h"

// Return the master ID with the highest priority that is currently requesting the bus
int busChannel::getPriorityMaster() {
    if (requesting[0]) return 0;  // Master 0 has highest priority
    if (requesting[1]) return 1;  // Master 1 has lower priority
    if (requesting[2]) return 2;  // Master 2 has lowest priority
    return -1;                    // No master is requesting
}

// Master sends memory request to the bus
void busChannel::masterMMreq(sc_lv<16> addr, sc_lv<16> writeData, sc_lv<16>& raeadData, int masterID,
    sc_logic readMem, sc_logic writeMem) {
    requesting[masterID] = true; // Mark this master as requesting access

    // Wait until this master becomes the highest priority requesting master
    while (getPriorityMaster() != masterID) {
        wait(slaveOprCompleted); // Wait until another master finishes
    }

    // Now this master is allowed to access the bus
    busBusy.lock();              // Lock the bus
    requesting[masterID] = false; // Clear the request flag

    // Set data on the shared bus
    addrOut = addr;
    writeDataOut = writeData;
    readMemOut = readMem;
    writeMemOut = writeMem;
    masterIDOut = masterID;

    // Decode target slave based on address
    goingToSlave = decodeSlave(addr.to_uint());

    if (goingToSlave >= 0 && goingToSlave <= 5) {
        if(false) std::cout << "[busChannel] goingToSlave " << goingToSlave << std::endl;
        requestMM[goingToSlave].notify(SC_ZERO_TIME); // Notify the selected slave

        // Wait for slave to respond
        wait(slaveOprCompleted);
        raeadData = readDataIn; // Return read data back to master
        if(false) std::cout << "[busChannel] slaveOprCompleted notified (memory ready). raeadData = " << raeadData << std::endl;
    }
    else {
        if(false) std::cout << "[busChannel] Invalid slave ID, skipping wait." << std::endl;
    }

    // Release the bus 
    busBusy.unlock();
    //slaveOprCompleted.notify(SC_ZERO_TIME);
}

// Slave retrieves the request sent by the master
void busChannel::slaveMMcollection(int slaveID,
    sc_lv<16>& addr,
    sc_lv<16>& data,
    sc_logic& readEnable,
    sc_logic& writeEnable) {
    if(false) std::cout << "[busChannel] waiting for slave ID = " << slaveID << ", goingToSlave = "<<goingToSlave << std::endl;
    if (slaveID != goingToSlave) {
        wait(requestMM[slaveID]); // Wait for request notification
    }
    // Read request details from the bus
    sc_uint<16> offset = 0;
    if (slaveID == 0) offset = 0x8000;
    else if (slaveID == 1) offset = 0x8008;
    else if (slaveID == 3) offset = 0x8010;
    else if (slaveID == 4) offset = 0x8015;
    else if (slaveID == 5) offset = 0x8020;
    
    sc_uint<16> addr_uint = addrOut.to_uint();
    addr = addr_uint - offset;
    
    data = writeDataOut;
    readEnable = readMemOut;
    writeEnable = writeMemOut;
    goingToSlave = -1;
    
}

// Map address to a specific slave (address decoding logic)
int busChannel::decodeSlave(sc_uint<16> addrInt) {
    const int MMA_START = 0x8000, MMA_END = 0x8003;
    const int DMA_START = 0x8008, DMA_END = 0x800B;
    const int PIC_START = 0x8010, PIC_END = 0x8014;
    const int FIRDMA_START = 0x8015, FIRDMA_END = 0x8017;
    const int FIR_START = 0x8020, FIR_END = 0x8040;

    if (addrInt >= MMA_START && addrInt <= MMA_END) {
        // if(false) std::cout << "[decodeSlave] Address 0x" << std::hex << addrInt << " -> Slave 0 (MMA)" << std::endl;
        return 0;
    }
    else if (addrInt >= DMA_START && addrInt <= DMA_END) {
        // if(false) std::cout << "[decodeSlave] Address 0x" << std::hex << addrInt << " -> Slave 1 (DMA)" << std::endl;
        return 1;
    }
    else if (addrInt >= PIC_START && addrInt <= PIC_END) {
        // if(false) std::cout << "[decodeSlave] Address 0x" << std::hex << addrInt << " -> Slave 3 (PIC)" << std::endl;
        return 3;
    }
    else if (addrInt >= FIRDMA_START && addrInt <= FIRDMA_END) {
        // if(false) std::cout << "[decodeSlave] Address 0x" << std::hex << addrInt << " -> Slave 4 (FIRDMA)" << std::endl;
        return 4;
    }
    else if (addrInt >= FIR_START && addrInt <= FIR_END) {
        // if(false) std::cout << "[decodeSlave] Address 0x" << std::hex << addrInt << " -> Slave 5 (FIR)" << std::endl;
        return 5;
    }
    else if (addrInt < 0x8000) {
        // if(false) std::cout << "[decodeSlave] Address 0x" << std::hex << addrInt << " -> Slave 2 (Memory)" << std::endl;
        return 2;
    }

    if(false) std::cout << "[decodeSlave] Address 0x" << std::hex << addrInt
        << " -> Invalid (no slave match)" << std::endl;
    return -1;
}

// Slave sends read data back to master
void busChannel::slaveMMresponse(sc_lv<16>& readData) {
    if(false) std::cout << "[busChannel::slaveMMresponse] Read Data = " << readData << std::endl;

    readDataIn = readData;               // Save data into bus channel
    slaveOprCompleted.notify(SC_ZERO_TIME);  // Notify master waiting for the response
    
}
