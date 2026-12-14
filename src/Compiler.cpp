#include "Compiler.h"


Compiler::Compiler									()
{
	Dpnd_Log_Eng		= new Dependency_Logger();
	Data_Log_Eng		= new Data_Logger();
	Data_Gen_Eng		= new Data_Generator();
	Code_Gen_Eng		= new Code_Generator();
	Network				= new NETWORK();
	HW					= new Hardware(Ava_Planes);

	Added_Lyr			= false;
	Added_Dir			= false;
	Added_Mtr			= false;
	Added_Out			= false;
	Added_Drm			= false;
	// Compiled			= false;
	All_done			= false;

	DA_Dump_dest		= "";
	DP_Dump_dest		= "";
	CG_Matr_file		= "";
	CG_Dump_dest		= "";
	CG_Outp_dest		= "";


	Inp_names.clear();
	Wgt_names.clear();
}


Compiler::~Compiler									()
{
}


void	Compiler::Compile							(
														int verbose, 
														bool rearrange,
														bool minimal)
{
	if (!Added_Lyr)			throw std::runtime_error("No Layers were added to the network;\nPlrase add some layers using ""Add_Layer_to_Notwork"" member.\n");
	if (!Added_Dir)			throw std::runtime_error("No Dump Directory were added;\nPlrase add a Dump directory using ""Add_Dump_Directory"" member.\n");
	if (!Added_Mtr)			throw std::runtime_error("No Material Directory were added;\nPlrase add a Material directory using ""Add_Material_Directory"" member.\n");
	if (!Added_Out)			throw std::runtime_error("No Output Directory were added;\nPlrase add an Output directory using ""Add_Output_Directory"" member.\n");
	if (!Added_Drm)			throw std::runtime_error("No DRAM output Directory were added;\nPlrase add a DRAM Output directory using ""Add_Dram_Directory"" member.\n");

	// Building the network
	Build_Network(verbose);

	//	Scheduling 
	Schedule_Dependencies(verbose);

	// Building Threads
	Build_Threads(verbose);

	// Mapping
	Map(verbose);

	//	Allocation
	Allocate(verbose);

	// Code Geneneration
	Generate_Codes(verbose, minimal);
	
	// Marking as compiled
	Compiled = true;
	if (rearrange)
	{
		Rearreng_Data(verbose, Inp_names, Wgt_names);
	}
	else if (verbose > 0)
	{
		std::cout << "[7/7] Data Re-arrengement Engine was dissabled. Skipping ..." << std::endl;
	}

	// Informing the completion of the compilation
	std::cout << "Compilation is Done!" << std::endl;
	All_done = true;
}


// Rearrenges the dataset and weights
void	Compiler::Rearreng_Data						(
														int verbose,
														std::vector<std::filesystem::path>	Inps,
														std::vector<std::filesystem::path>	Wgts)
{
	if (!Compiled)	throw std::runtime_error("Please Compile Before re-arrenging the dataset.\n");

	std::vector<size_t> Ilids;
	std::vector<size_t> Wlids;

	// Data re-arrangement
	if (verbose>0)	
	{
		std::cout << "[7/7] Running Data Re-arrengement Engine ..." << std::endl;
	}
	Data_Gen_Eng->Get_Inps_info(Network, Ilids);
	Data_Gen_Eng->Get_Wgts_info(Network, Wlids);
	
	if (Ilids.size() != Inps.size()) throw std::runtime_error("inconsistent number of input input  files (" + std::to_string(Inps.size()) + ") with the number of input       layers (" + std::to_string(Ilids.size()) + ").\n\thint: increase the bach size to add more input data");
	if (Wlids.size() != Wgts.size()) throw std::runtime_error("inconsistent number of input weight files (" + std::to_string(Wgts.size()) + ") with the number of convolution layers (" + std::to_string(Wlids.size()) + ").\n");

	Data_Gen_Eng->load_input_files (Inps);
	Data_Gen_Eng->load_Weight_files(Wgts);
	Data_Gen_Eng->Generate(Data_Log_Eng, DG_DRAM_dest, --verbose);
	if (verbose>0)	
	{
		std::cout << "[7/7] Running Data Re-arrengement Engine Done!" << std::endl << std::endl << std::endl;
	}

}


// Adds layer to the network:
size_t	Compiler::Add_Layer_to_Notwork				(
														Layer_2D_Types ltype,
														Conv_Layer_Info linfo,
														Conv_Layer_Info lmaxes)
{
	Added_Lyr = true;
	return Network->Add_Layer(ltype, linfo, lmaxes);
}


// Adds layer to the network:
size_t	Compiler::Add_Layer_to_Notwork				(
														Layer_2D_Types ltype,
														Conv_Layer_Info linfo,
														Conv_Layer_Info lmaxes,
														MaxP_Layer_Info MP_window)
{
	Added_Lyr = true;
	return Network->Add_Layer(ltype, linfo, lmaxes, MP_window);
}


// Adds a Dump location
void	Compiler::Add_Dump_Directory				(
														std::filesystem::path dir)
{
	if (!std::filesystem::exists(dir))	std::filesystem::create_directory(dir);

	DA_Dump_dest = dir / ("Data_Logger");
	DP_Dump_dest = dir / ("Dependency_Logger");
	CG_Dump_dest = dir / ("Code_Gen");
	
	std::filesystem::create_directory(dir);
	std::filesystem::create_directory(DA_Dump_dest);
	std::filesystem::create_directory(DP_Dump_dest);

	Added_Dir = true;
}


// Adds directory for saving generated data files 
void	Compiler::Add_Data_Gen_Directory			(
														std::vector<std::filesystem::path> Inps,
														std::vector<std::filesystem::path> Wgts)
{
	Inp_names = Inps;
	Wgt_names = Wgts;
}


// Adds a source directory 
void	Compiler::Add_HAL_Directory					(
														std::filesystem::path src)
{
	CG_Matr_file	= src;
	Added_Mtr		= true;
}


// Adds a DRAM output directory 
void	Compiler::Add_Dram_Directory				(
														std::filesystem::path src)
{
	DG_DRAM_dest	= src;
	Added_Drm		= true;
}


// Adds a source directory 
void	Compiler::Add_Output_Directory				(
														std::filesystem::path src)
{
	std::filesystem::create_directory(src);
	std::filesystem::create_directory(src / ("include"));
	std::filesystem::create_directory(src / ("src"));
	CG_Outp_dest	= src;
	Added_Out		= true;
}


// Reports something
void	Compiler::Report							(
														size_t report)
{
	if (!All_done)		throw std::runtime_error("The compilation has not finished yet.\n");
	
	std::cout << "Size of Data_Log_Eng: " << Data_Log_Eng->size() << std::endl;
	std::cout << "Size of Dpnd_Log_Eng: " << Dpnd_Log_Eng->size() << std::endl;
	std::cout << "Size of Data_Gen_Eng: " << Data_Gen_Eng->Generated_file_size()	<< std::endl;
	std::cout << "\t\tInputs:   "	<< std::setw(8) << Data_Gen_Eng->Generated_Input_files_size()	<< std::endl;
	std::cout << "\t\tWeights:  "	<< std::setw(8) << Data_Gen_Eng->Generated_Weight_files_size()	<< std::endl;
	std::cout << "\t\tZeros:    "	<< std::setw(8) << Data_Gen_Eng->Generated_Zero_files_size()	<< std::endl;

	
	if ((report & 255) != 0) 
		std::cout << "Generating report files:" << std::endl;
	
	if ((report & 1) != 0)
	{
		std::cout << "Nodes						information report file:" 		<< std::endl;
		Dpnd_Log_Eng->print_file									(DP_Dump_dest / "Nodes.txt");
	}
	if ((report & 2) != 0)
	{
		std::cout << "Nodes (RS)                information report file:" 		<< std::endl;
		Dpnd_Log_Eng->print_file									(DP_Dump_dest / ("Nodes_Reshaped.txt"));
	}
	if ((report & 4) != 0)
	{
		std::cout << "Data Blocks               information report file:" 		<< std::endl;
		Data_Log_Eng->print_file									(DA_Dump_dest / ("Data.txt"));
	}
	if ((report & 8) != 0)
	{
		std::cout << "Generatable Data files    information report file:" 		<< std::endl;
		Data_Log_Eng->Print_Generatable_Data_files					(DA_Dump_dest / ("Generatable_Data_files.txt"));
	}
	if ((report & 16) != 0)
	{
		std::cout << "Threads                   information report file:" 		<< std::endl;
		Dpnd_Log_Eng->print_Thread_info_file						(DP_Dump_dest / ("Threads.txt"));
	}
	if ((report & 32) != 0)
	{
		std::cout << "Threads (OPT)             information report file:" 		<< std::endl;
		Dpnd_Log_Eng->print_Optimized_Execution_Thread_info_file	(DP_Dump_dest / ("Threads_opt.txt"));
	}
	if ((report & 64) != 0)
	{
		std::cout << "Mapping (RAW)             information report file:" 		<< std::endl;
		Dpnd_Log_Eng->print_mapping_file							(DP_Dump_dest / "Mapping_Raw.txt");
	}
	if ((report & 128) != 0)
	{
		std::cout << "Mapping                   information report file:" 		<< std::endl;
		Dpnd_Log_Eng->print_mapping_file							(DP_Dump_dest / ("Mapping.txt"));
	}
	if ((report & 256) != 0)
	{
		std::cout << "Spacing                   information report file:" 		<< std::endl;
		Code_Gen_Eng->Print_Spacing									(Data_Log_Eng, CG_Dump_dest);
	}

	if ((report & 511) != 0) 
		std::cout << std::endl <<   "Files are Generated" 			<< std::endl;
	
}












// Builds the network and its dependencies
void	Compiler::Build_Network						(
														int verbose)
{
	bool bit;

	// Building the network
	if (verbose>0)	
	{
		std::cout << "[1/7] Compiling the Network ... " << std::endl;
	}

	bit = Network->Build_Network(Data_Log_Eng, Dpnd_Log_Eng, --verbose);
	if (verbose>0)	
	{
		std::cout << "[1/7] Network Compilation Was " << Res_Dec(bit) << std::endl;
	}
}


// Schedules the dependencies
void	Compiler::Schedule_Dependencies				(
														int verbose)
{
	size_t tmp;

	//	Scheduling 
	if (verbose>0)	
	{
		std::cout << "[2/7] Running Scheduling Engine ..." << std::endl;
	}

	if (verbose>0)	
	{
		std::cout << "[2/7] Total Node: " << Dpnd_Log_Eng->size() << std::endl;
	}

	tmp = Dpnd_Log_Eng->Schedule_Nodes(--verbose);

	if (verbose>0)	
	{
		std::cout << "[2/7] Scheduling Engine Done!" << std::endl;
	}

	if (verbose>0)	
	{
		std::cout << "[2/7] Nodes that did not scheduled: " << Dpnd_Log_Eng->size() - tmp << std::endl;
	}

}


// Builds Executing threads
void	Compiler::Build_Threads						(
														int verbose)
{
	bool bit;

	// Building Threads
	if (verbose>0)	std::cout << "[3/7] Running Thread Building Engine ..." << std::endl;
	bit =			Dpnd_Log_Eng->Build_Threads(--verbose);
	if (verbose>0)	std::cout << "[3/7] Thread Building Engine Done!" << std::endl;
	if (verbose>0)	std::cout << "[3/7] Result of Thread Building Engine: " << Res_Dec(bit) << std::endl;
	if (verbose>0)	std::cout << "[3/7] Running Thread Optimization Engine ..." << std::endl;
	bit =			Dpnd_Log_Eng->Optimizing_Execution_Threads(--verbose);
	if (verbose>0)	std::cout << "[3/7] Thread Optimization Engine Done!" << std::endl;
}


// Maps the Nodes on the actual Hardware
void	Compiler::Map								(
														int verbose)
{
	//bool bit;
	size_t tmp;

	// Mapping
	if (verbose>0)	
	{
		std::cout << "[4/7] Running Mapping Engine ..." << std::endl;
	}

	tmp = Dpnd_Log_Eng->Map(Data_Log_Eng, HW, --verbose);

	if (verbose>0)	
	{
		std::cout << "[4/7] Mapping Engine Done!" << std::endl;
	}

	if (verbose>0)	
	{
		std::cout << "[4/7] Nodes that did not Mapped: " << Dpnd_Log_Eng->size() - tmp << std::endl;
	}

	if (verbose>0)	
	{
		std::cout << "[4/7] Calculating Timing ..." << std::endl;
	}

	tmp = Dpnd_Log_Eng->Calculate_Data_Block_Timing(Data_Log_Eng);

	if (verbose>0)	
	{
		std::cout << "[4/7] Timing Calculation Done!" << std::endl;
	}

	if (verbose>0)	
	{
		std::cout << "[4/7] Last Time: " << tmp << std::endl;
	}

}


// Allocates the memory blocks
void	Compiler::Allocate							(
														int verbose)
{
	//bool bit;
	size_t Icnt;	// Input	Data Block Count
	size_t Wcnt;	// Weight	Data Block Count
	size_t Ocnt;	// Output	Data Block Count
	size_t Pcnt;	// P-Sums	Data Block Count
	size_t Ifst;	// Input	Location Offset
	size_t Wfst;	// Weight	Location Offset
	size_t Ofst;	// Output	Location Offset
	size_t Pfst;	// P-Sums	Location Offset
	size_t Efst;	// End		Location 


	//	Allocation
	if (verbose>0)	
	{
		std::cout << "[5/7] Running Allocation Engine ..." << std::endl;
	}

	Dpnd_Log_Eng->Allocte(Data_Log_Eng, --verbose);

	Dpnd_Log_Eng->Get_Required_Spaces(Icnt, Wcnt, Ocnt, Pcnt, Ifst, Wfst, Ofst, Pfst, Efst);

	if (verbose>0)	
	{
		std::cout << std::dec;
	}

	if (verbose>0)	
	{
		std::cout << "[5/7] Number of Input  Data Block Needed: " << std::setw(8) << Icnt << "\t\tStarting At: " << std::setw(8) << Ifst << std::endl;
	}

	if (verbose>0)	
	{
		std::cout << "[5/7] Number of Weight Data Block Needed: " << std::setw(8) << Wcnt << "\t\tStarting At: " << std::setw(8) << Wfst << std::endl;
	}

	if (verbose>0)	
	{
		std::cout << "[5/7] Number of Output Data Block Needed: " << std::setw(8) << Ocnt << "\t\tStarting At: " << std::setw(8) << Ofst << std::endl;
	}

	if (verbose>0)	
	{
		std::cout << "[5/7] Number of P-Sums Data Block Needed: " << std::setw(8) << Pcnt << "\t\tStarting At: " << std::setw(8) << Pfst << std::endl;
	}

	if (verbose>0)	
	{
		std::cout << "[5/7] \t\t\t\t\t\t\t  Ending At: " << std::setw(8) << Efst << std::endl;
	}

	if (verbose>0)	
	{
		std::cout << "[5/7] Allocation Engine Done!" << std::endl;
	}

}


// Generats the code
void	Compiler::Generate_Codes					(
														int verbose,
														bool minimal)
{
	// Code Geneneration
	if (verbose>0)	
	{
		std::cout << "[6/7] Running Code Generator Engine ..." << std::endl;
	}

	Code_Gen_Eng->Extract_PE_Execution_Info(Dpnd_Log_Eng);

	Code_Gen_Eng->Code_Wizard(Dpnd_Log_Eng, Data_Log_Eng, Network, CG_Matr_file, CG_Outp_dest, --verbose, minimal);
	
	if (verbose>0)	
	{
		std::cout << "[6/7] Code Generator Engine Done!" << std::endl;
	}

}






