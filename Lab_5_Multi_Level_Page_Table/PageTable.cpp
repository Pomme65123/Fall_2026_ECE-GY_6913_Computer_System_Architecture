#include <iostream>
#include <string>
#include <vector>
#include <bitset>
#include <fstream>
#include <iomanip>
#include <sstream>

using namespace std;

#define MemSize (65536)

class PhyMem
{
public:
  bitset<32> readdata;
  PhyMem()
  {
    DMem.resize(MemSize);
    ifstream dmem;
    string line;
    int i = 0;
    dmem.open("pt_initialize.txt");
    if (dmem.is_open())
    {
      while (getline(dmem, line))
      {
        DMem[i] = bitset<8>(line);
        i++;
      }
    }
    else
      cout << "Unable to open page table init file";
    dmem.close();
  }
  bitset<32> outputMemValue(bitset<12> Address)
  {
    bitset<32> readdata;
    unsigned long addr = Address.to_ulong();

    // Big-endian
    unsigned long value = (DMem[addr].to_ulong() << 24) |
                          (DMem[addr + 1].to_ulong() << 16) |
                          (DMem[addr + 2].to_ulong() << 8) |
                          (DMem[addr + 3].to_ulong());

    readdata = bitset<32>(value);

    return readdata;
  }

private:
  vector<bitset<8>> DMem;
};

int main(int argc, char *argv[])
{
  PhyMem myPhyMem;

  ifstream traces;
  ifstream PTB_file;
  ofstream tracesout;

  string outname;
  outname = "pt_results.txt";

  traces.open(argv[1]);
  PTB_file.open(argv[2]);
  tracesout.open(outname.c_str());

  // Initialize the PTBR
  bitset<12> PTBR;
  PTB_file >> PTBR;

  string line;
  bitset<14> virtualAddr;

  /*********************************** ↓↓↓ Todo: Implement by you ↓↓↓ ******************************************/

  // Read a virtual address from the PageTable and convert it to the physical address - CSA23
  if (traces.is_open() && tracesout.is_open())
  {
    while (getline(traces, line))
    {
      if (!line.empty() && line.back() == '\r')
      {
        line.pop_back();
      }
      if (line.empty())
      {
        continue;
      }

      virtualAddr = bitset<14>(line);
      unsigned long va = virtualAddr.to_ulong();

      // [13:10] [9:6] [5:0]
      unsigned long outerIndex = (va >> 10) & 0xF;
      unsigned long innerIndex = (va >> 6) & 0xF;
      unsigned long offset = va & 0x3F;

      int outerValid{};
      int innerValid{};
      unsigned long physAddr{};
      unsigned long memVal{};

      unsigned long outerPTEAddr = (PTBR.to_ulong() + (outerIndex << 2)) & 0xFFF;
      bitset<32> outerPTE = myPhyMem.outputMemValue(bitset<12>(outerPTEAddr));
      outerValid = outerPTE[0] ? 1 : 0;

      if (outerValid == 1)
      {
        unsigned long innerTableBase = (outerPTE.to_ulong() >> 20) & 0xFFF;
        unsigned long innerPTEAddr = (innerTableBase + (innerIndex << 2)) & 0xFFF;
        bitset<32> innerPTE = myPhyMem.outputMemValue(bitset<12>(innerPTEAddr));
        innerValid = innerPTE[0] ? 1 : 0;

        if (innerValid == 1)
        {
          unsigned long pageBase = (innerPTE.to_ulong() >> 20) & 0xFFF;
          physAddr = (pageBase + offset) & 0xFFF;
          memVal = myPhyMem.outputMemValue(bitset<12>(physAddr)).to_ulong();
        }
      }

      tracesout << outerValid << ", "
                << innerValid << ", "
                << "0x" << hex << setw(3) << setfill('0') << physAddr << ", "
                << "0x" << hex << setw(8) << setfill('0') << memVal << dec << "\n";
    }
    traces.close();
    tracesout.close();
  }

  else
    cout << "Unable to open trace or traceout file ";

  return 0;
}
