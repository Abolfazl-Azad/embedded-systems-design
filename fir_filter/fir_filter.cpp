#include <iostream>
#include <fstream>
#include <vector>
#include <cstdint>

using namespace std;


int main()
{
    ifstream sampleFile("noisy.txt");

    vector<int16_t> x;

    int value;

    while(sampleFile >> value){
        x.push_back((int16_t)value);
    }

    sampleFile.close();

    cout<<"Loaded samples: "<<x.size() <<endl;

    ifstream coeffFile("coefficients.txt");

    vector<int16_t> h;

    while(coeffFile >> value){
        h.push_back((int16_t)value);
    }

    coeffFile.close();

    int TAPS = h.size();

    // FIR filter
    vector<int16_t> y(x.size());

    for(size_t n=0;n<x.size();n++) {

        int64_t acc=0;

        for(int k=0;k<TAPS;k++){
            if(n>=k)
            {
                acc +=(int32_t)x[n-k] * (int32_t)h[k];
            }

        }

        // Q1.15 scaling
        acc >>= 15;

        if(acc>32767)
            acc=32767;

        if(acc<-32768)
            acc=-32768;

        y[n]=(int16_t)acc;

    }

    ofstream out("filtered.txt");


    for(auto s:y){
        out << s << "\n";
    }

    out.close();

    cout<<"Filtering complete\n";
    cout<<"Output: filtered.txt\n";


    return 0;
}