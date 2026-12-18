#pragma once

//#define	MAX_MEM	16777216	// Changed 14.4.2023 (1.23.07) from 262144 to 16777216 to support SPI FLASH up to 128 Mbit
//#define	MAX_MEM	8388608	// Changed 14.4.2023 (1.23.07) from 262144 to 8388608 to support SPI FLASH up to 64 Mbit
#define	MAX_MEM	262144	// Orig value
#define	MAX_EE	8192
#define	MAX_CFG	2048 // Changed on 1.22.04 9 -> 18 to support Q83/Q84 devices. Changed to 2048 to support dsPIC33AK
#define	MAX_CFG_STD	18	// Max number of config words on other devices than dsPIC33AK
#define	MAX_UID	128		// Changed on 1.22.02 128->256 to support devices with 128 UserID words - not needed, changed back

class CDeviceData
{
	public:
		CDeviceData(void);
		~CDeviceData(void);
		void ResizeProgramMemory(unsigned int newSize);
		void ClearAllData(unsigned int progMemSize, unsigned short int eeMemSize, int numConfigs, 
							   unsigned char  numIDs, unsigned int memBlankVal, int eeBytes, int idBytes, 
							   unsigned short int configBlank[], unsigned int OSCCALInit);
		void ClearProgramMemory(unsigned int progMemSize, unsigned int memBlankVal);
		void ClearConfigWords(int numConfigs, unsigned short int configBlank[], unsigned int deviceBlank);
		void ClearUserIDs(unsigned char numIDs, int idBytes, unsigned int memBlankVal);
		void ClearEEPromMemory(unsigned short int eeMemSize, int eeBytes, unsigned int memBlankVal);

		//unsigned int ProgramMemory[MAX_MEM];
		unsigned int *ProgramMemory;
		unsigned int PmemDepth;
		unsigned int EEPromMemory[MAX_EE];
		unsigned int ConfigWords[MAX_CFG];
		unsigned int UserIDs[MAX_UID];
		unsigned int OSCCAL;
		unsigned int BandGap;
};
