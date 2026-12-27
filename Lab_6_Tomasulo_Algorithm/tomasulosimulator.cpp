#include <iostream>
#include <fstream>
#include <sstream>
#include <vector>
#include <algorithm>
#include <assert.h>
#include <limits>

using std::cout;
using std::endl;
using std::string;
using std::vector;

string inputtracename = "trace.txt";
// remove the ".txt" and add ".out.txt" to the end as output name
string outputtracename = inputtracename.substr(0, inputtracename.length() - 4) + ".out.txt";
string hardwareconfigname = "config.txt";

enum Operation
{
	ADD,
	SUB,
	MULT,
	DIV,
	LOAD,
	STORE
};
// The execute cycle of each operation: ADD, SUB, MULT, DIV, LOAD, STORE
const int OperationCycle[6] = {2, 2, 10, 40, 2, 2};

struct HardwareConfig
{
	int LoadRSsize;	 // number of load reservation stations
	int StoreRSsize; // number of store reservation stations
	int AddRSsize;	 // number of add reservation stations
	int MultRSsize;	 // number of multiply reservation stations
	int FRegSize;	 // number of fp registers
};

// We use the following structure to record the time of each instruction
struct InstructionStatus
{
	int cycleIssued;
	int cycleExecuted; // execution completed
	int cycleWriteResult;
};

// Register Result Status structure
struct RegisterResultStatus
{
	string ReservationStationName;
	bool dataReady;
};

struct Instruction
{
	Operation op;
	string dest;
	string src1;
	string src2;
	string offset;
	string base;
};

class RegisterResultStatuses
{
public:
	RegisterResultStatuses() = default;

	void Initialize(int registerCount)
	{
		_registers.assign(registerCount, {"", false});
	}

	int Size() const
	{
		return static_cast<int>(_registers.size());
	}

	RegisterResultStatus Get(int registerIndex) const
	{
		return _registers.at(registerIndex);
	}

	void SetDestination(int registerIndex, const string &reservationStationName)
	{
		_registers.at(registerIndex).ReservationStationName = reservationStationName;
		_registers.at(registerIndex).dataReady = false;
	}

	void Broadcast(const string &reservationStationName)
	{
		for (RegisterResultStatus &status : _registers)
		{
			if (status.ReservationStationName == reservationStationName)
			{
				status.dataReady = true;
			}
		}
	}

	string _printRegisterResultStatus() const
	{
		std::ostringstream result;
		for (int idx{}; idx < _registers.size(); idx++)
		{
			result << "F" + std::to_string(idx) << ": ";
			result << _registers[idx].ReservationStationName << ", ";
			result << "dataRdy: " << (_registers[idx].dataReady ? "Y" : "N") << ", ";
			result << "\n";
		}
		return result.str();
	}
private:
	vector<RegisterResultStatus> _registers;
};

struct ReservationStation
{
	string name;
	bool busy = false;
	Operation op = ADD;
	string Vj;
	string Vk;
	string Qj;
	string Qk;
	int instructionIndex = -1;
	int destinationRegister = -1;
	string A;
	int executionRemaining = -1;
	bool readyDeferred = false;
	int cycleCompleted = -1;
	int cycleWriteCandidate = -1;
};
class ReservationStations
{
public:
	ReservationStations() = default;

	void Initialize(const HardwareConfig &config)
	{
		_stations.clear();
		AddStations("Load", LOAD, config.LoadRSsize);
		AddStations("Store", STORE, config.StoreRSsize);
		AddStations("Add", ADD, config.AddRSsize);
		AddStations("Mult", MULT, config.MultRSsize);
	}

	vector<ReservationStation> &Stations()
	{
		return _stations;
	}

	const vector<ReservationStation> &Stations() const
	{
		return _stations;
	}

	bool Issue(const Instruction &instruction,
			   int instructionIndex,
			   RegisterResultStatuses &registerStatus)
	{
		string stationPrefix;
		Operation issueOp = instruction.op;
		if (issueOp == LOAD)
			stationPrefix = "Load";
		else if (issueOp == STORE)
			stationPrefix = "Store";
		else if (issueOp == ADD || issueOp == SUB)
			stationPrefix = "Add";
		else
			stationPrefix = "Mult";

		for (ReservationStation &station : _stations)
		{
			if (station.busy || station.name.substr(0, stationPrefix.size()) != stationPrefix)
				continue;

			station.busy = true;
			station.op = issueOp;
			station.Vj = "";
			station.Vk = "";
			station.Qj = "";
			station.Qk = "";
			station.instructionIndex = instructionIndex;
			station.destinationRegister = -1;
			station.A = instruction.offset;
			station.executionRemaining = -1;
			station.readyDeferred = false;
			station.cycleCompleted = -1;
			station.cycleWriteCandidate = -1;

			if (issueOp == LOAD)
			{
				station.destinationRegister = ParseRegister(instruction.dest);
				registerStatus.SetDestination(station.destinationRegister, station.name);
			}
			else if (issueOp == STORE)
			{
				ReadOperand(instruction.src1, station.Vj, station.Qj, registerStatus);
			}
			else
			{
				ReadOperand(instruction.src1, station.Vj, station.Qj, registerStatus);
				ReadOperand(instruction.src2, station.Vk, station.Qk, registerStatus);
				station.destinationRegister = ParseRegister(instruction.dest);
				registerStatus.SetDestination(station.destinationRegister, station.name);
			}
			return true;
		}
		return false;
	}

	static int ParseRegister(const string &registerName)
	{
		return std::stoi(registerName.substr(1));
	}

	bool AllEmpty() const
	{
		for (const ReservationStation &station : _stations)
		{
			if (station.busy)
				return false;
		}
		return true;
	}

private:
	void AddStations(const string &prefix, Operation op, int count)
	{
		(void)op;
		for (int idx{}; idx < count; idx++)
		{
			ReservationStation station;
			station.name = prefix + std::to_string(idx);
			_stations.push_back(station);
		}
	}

	void ReadOperand(const string &registerName,
					 string &value,
					 string &queueName,
					 const RegisterResultStatuses &registerStatus)
	{
		if (registerName.empty())
			return;
		int registerIndex = ParseRegister(registerName);
		RegisterResultStatus status = registerStatus.Get(registerIndex);
		if (status.dataReady)
		{
			value = registerName;
			queueName = "";
		}
		else
		{
			value = "";
			queueName = status.ReservationStationName;
		}
	}

private:
	vector<ReservationStation> _stations;
};

class CommonDataBus
{
public:
	void Broadcast(const string &stationName)
	{
		_value = stationName;
		_ready = true;
	}

	void Clear()
	{
		_ready = false;
		_value = "";
	}

	bool Ready() const
	{
		return _ready;
	}

	string Value() const
	{
		return _value;
	}

private:
	bool _ready = false;
	string _value;
};

static bool ParseOperation(const string &operationName, Operation &op)
{
	if (operationName == "ADD")
		op = ADD;
	else if (operationName == "SUB")
		op = SUB;
	else if (operationName == "MULT")
		op = MULT;
	else if (operationName == "DIV")
		op = DIV;
	else if (operationName == "LOAD")
		op = LOAD;
	else if (operationName == "STORE")
		op = STORE;
	else
		return false;
	return true;
}

static bool ValidRegister(const string &name, int registerCount)
{
	if (name.size() < 2 || name[0] != 'F')
		return false;
	int index{};
	for (size_t i = 1; i < name.size(); i++)
	{
		if (name[i] < '0' || name[i] > '9')
			return false;
		int digit = name[i] - '0';
		if (index > (std::numeric_limits<int>::max() - digit) / 10)
			return false;
		index = index * 10 + digit;
	}
	return index < registerCount;
}

static bool ValidImmediate(const string &value)
{
	size_t index{};
	if (!value.empty() && (value[0] == '-' || value[0] == '+'))
		index++;
	if (index == value.size())
		return false;
	for (; index < value.size(); index++)
	{
		if (value[index] < '0' || value[index] > '9')
			return false;
	}
	return true;
}

static bool OperandsReady(const ReservationStation &station)
{
	return station.Qj.empty() && station.Qk.empty();
}

void PrintRegisterResultStatus4Grade(const string &filename,
									 const RegisterResultStatuses &registerResultStatus,
									 const int thiscycle);

// Function to simulate the Tomasulo algorithm
void simulateTomasulo(const HardwareConfig &hardwareConfig,
					  const vector<Instruction> &instructions,
					  RegisterResultStatuses &registerResultStatus,
					  vector<InstructionStatus> &instructionStatus)
{
	ReservationStations reservationStations;
	reservationStations.Initialize(hardwareConfig);
	CommonDataBus commonDataBus;

	int thiscycle = 1; // start cycle: 1
	size_t nextInstruction{};

	while (nextInstruction < instructions.size() || !reservationStations.AllEmpty())
	{
		commonDataBus.Clear();

		ReservationStation *oldestReady = nullptr;
		for (ReservationStation &station : reservationStations.Stations())
		{
			if (station.busy && station.cycleWriteCandidate != -1 &&
				station.cycleWriteCandidate <= thiscycle &&
				(oldestReady == nullptr || station.instructionIndex < oldestReady->instructionIndex))
			{
				oldestReady = &station;
			}
		}
		if (oldestReady != nullptr)
			commonDataBus.Broadcast(oldestReady->name);

		if (commonDataBus.Ready())
		{
			string stationName = commonDataBus.Value();
			for (ReservationStation &station : reservationStations.Stations())
			{
				if (!station.busy || station.name != stationName)
					continue;

				if (station.op != STORE)
					registerResultStatus.Broadcast(station.name);

				for (ReservationStation &consumer : reservationStations.Stations())
				{
					if (!consumer.busy)
						continue;
					if (consumer.Qj == station.name)
					{
						consumer.Qj = "";
						consumer.Vj = station.name;
						consumer.readyDeferred = true;
					}
					if (consumer.Qk == station.name)
					{
						consumer.Qk = "";
						consumer.Vk = station.name;
						consumer.readyDeferred = true;
					}
				}

				instructionStatus.at(station.instructionIndex).cycleWriteResult = thiscycle;
				station.busy = false;
				break;
			}
		}

		for (ReservationStation &station : reservationStations.Stations())
		{
			if (!station.busy || station.cycleCompleted != -1)
				continue;
			if (!OperandsReady(station))
				continue;

			if (station.executionRemaining == -1)
			{
				station.executionRemaining = OperationCycle[station.op];
				if (station.readyDeferred)
					station.readyDeferred = false;
				else
					station.executionRemaining--;
			}
			else if (!station.readyDeferred)
			{
				station.executionRemaining--;
			}
			station.readyDeferred = false;

			if (station.executionRemaining == 0)
			{
				station.cycleCompleted = thiscycle;
				instructionStatus.at(station.instructionIndex).cycleExecuted = thiscycle;
				station.cycleWriteCandidate = thiscycle + 1;
			}
		}

		// Issue new instruction in each cycle
		if (nextInstruction < instructions.size())
		{
			if (reservationStations.Issue(instructions[nextInstruction],
										  static_cast<int>(nextInstruction),
										  registerResultStatus))
			{
				instructionStatus.at(nextInstruction).cycleIssued = thiscycle;
				nextInstruction++;
			}
		}

		// At the end of this cycle, we need this function to print all registers status for grading
		PrintRegisterResultStatus4Grade(outputtracename, registerResultStatus, thiscycle);

		thiscycle++;
	}
};

void PrintResult4Grade(const string &filename, const vector<InstructionStatus> &instructionStatus)
{
	std::ofstream outfile(filename, std::ios_base::app);
	outfile << "Instruction Status:\n";
	for (int idx{}; idx < instructionStatus.size(); idx++)
	{
		outfile << "Instr" << idx << ": ";
		outfile << "Issued: " << instructionStatus[idx].cycleIssued << ", ";
		outfile << "Completed: " << instructionStatus[idx].cycleExecuted << ", ";
		outfile << "Write Result: " << instructionStatus[idx].cycleWriteResult << ", ";
		outfile << "\n";
	}
	outfile.close();
}

/*
print the register result status each 5 cycles
@param filename: output file name
@param registerResultStatus: register result status
@param thiscycle: current cycle
*/
void PrintRegisterResultStatus4Grade(const string &filename,
									 const RegisterResultStatuses &registerResultStatus,
									 const int thiscycle)
{
	if (thiscycle % 5 != 0)
		return;
	std::ofstream outfile(filename, std::ios_base::app); // append result to the end of file
	outfile << "Cycle " << thiscycle << ":\n";
	outfile << registerResultStatus._printRegisterResultStatus() << "\n";
	outfile.close();
}

int main(int argc, char **argv)
{
	if (argc != 1 && argc != 3)
	{
		std::cerr << "Usage: tomasulosimulator.out [config.txt trace.txt]\n";
		return 1;
	}
	if (argc > 1)
	{
		hardwareconfigname = argv[1];
		inputtracename = argv[2];
	}
	if (inputtracename.size() >= 4 &&
		inputtracename.substr(inputtracename.size() - 4) == ".txt")
		outputtracename = inputtracename.substr(0, inputtracename.size() - 4) + ".out.txt";
	else
		outputtracename = inputtracename + ".out.txt";

	HardwareConfig hardwareConfig;
	std::ifstream config;
	config.open(hardwareconfigname);
	if (!config)
	{
		cout << "Unable to open hardware config: " << hardwareconfigname << "\n";
		return 1;
	}
	config >> hardwareConfig.LoadRSsize;  // number of load reservation stations
	config >> hardwareConfig.StoreRSsize; // number of store reservation stations
	config >> hardwareConfig.AddRSsize;	  // number of add reservation stations
	config >> hardwareConfig.MultRSsize;  // number of multiply reservation stations
	config >> hardwareConfig.FRegSize;	  // number of fp registers
	if (!config || hardwareConfig.LoadRSsize < 0 || hardwareConfig.StoreRSsize < 0 ||
		hardwareConfig.AddRSsize < 0 || hardwareConfig.MultRSsize < 0 || hardwareConfig.FRegSize < 0)
	{
		std::cerr << "Invalid hardware configuration: " << hardwareconfigname << "\n";
		return 1;
	}
	config.close();

	std::ifstream trace(inputtracename);
	if (!trace)
	{
		cout << "Unable to open trace: " << inputtracename << "\n";
		return 1;
	}

	// Initialize the register result status
	RegisterResultStatuses registerResultStatus;
	registerResultStatus.Initialize(hardwareConfig.FRegSize);

	// Initialize the instruction status table
	vector<InstructionStatus> instructionStatus;
	vector<Instruction> instructions;
	string line;
	int lineNumber{};
	while (std::getline(trace, line))
	{
		lineNumber++;
		std::istringstream input(line);
		string operationName;
		if (!(input >> operationName))
			continue;

		Instruction instruction;
		if (!ParseOperation(operationName, instruction.op))
		{
			std::cerr << "Unknown operation on trace line " << lineNumber << ": " << operationName << "\n";
			return 1;
		}
		if (instruction.op == LOAD)
		{
			input >> instruction.dest >> instruction.offset >> instruction.base;
		}
		else if (instruction.op == STORE)
		{
			input >> instruction.src1 >> instruction.offset >> instruction.base;
		}
		else
		{
			input >> instruction.dest >> instruction.src1 >> instruction.src2;
		}

		string extra;
		if (!input || (input >> extra) ||
			((instruction.op == LOAD || instruction.op == STORE) &&
			 (!ValidImmediate(instruction.offset) || !ValidImmediate(instruction.base))) ||
			(instruction.op != STORE && !ValidRegister(instruction.dest, hardwareConfig.FRegSize)) ||
			(instruction.op != LOAD && !ValidRegister(instruction.src1, hardwareConfig.FRegSize)) ||
			(instruction.op != LOAD && instruction.op != STORE &&
			 !ValidRegister(instruction.src2, hardwareConfig.FRegSize)))
		{
			std::cerr << "Invalid instruction on trace line " << lineNumber << "\n";
			return 1;
		}
		int stationCount = instruction.op == LOAD ? hardwareConfig.LoadRSsize : instruction.op == STORE						   ? hardwareConfig.StoreRSsize
																			: (instruction.op == ADD || instruction.op == SUB) ? hardwareConfig.AddRSsize
																															   : hardwareConfig.MultRSsize;
		if (stationCount == 0)
		{
			std::cerr << "No reservation station for " << operationName
					  << " on trace line " << lineNumber << "\n";
			return 1;
		}
		instructions.push_back(instruction);
		instructionStatus.push_back({0, 0, 0});
	}
	if (trace.bad())
	{
		std::cerr << "Unable to read trace: " << inputtracename << "\n";
		return 1;
	}
	trace.close();

	{
		std::ofstream outfile(outputtracename, std::ios_base::trunc);
		if (!outfile)
		{
			std::cerr << "Unable to write output: " << outputtracename << "\n";
			return 1;
		}
	}

	// Simulate Tomasulo:
	simulateTomasulo(hardwareConfig, instructions, registerResultStatus, instructionStatus);

	PrintResult4Grade(outputtracename, instructionStatus);

	return 0;
}
