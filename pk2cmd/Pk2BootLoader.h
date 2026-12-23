#pragma once
#include "PICkitFunctions.h"

#define MAX_BLLINE_LEN 80
#define PK3_BOOTLOADER_FILENAME "PK3BLV011405.hex"	// MPLAB bootloader, expected to be in same directory as the OS hex file

class Pk2BootLoader
{
public:
	Pk2BootLoader(void);
	~Pk2BootLoader(void);
	bool ReadHexAndDownload(_TCHAR* fileName, CPICkitFunctions* picFuncs, int unitIndex);
	bool ReadHexAndVerify(_TCHAR* fileName, CPICkitFunctions* picFuncs);
	int ParseHex(_TCHAR* characters, int length);
	bool Pk3DownloadOS(_TCHAR* fileName, CPICkitFunctions* picFuncs, int unitIndex);
	bool Pk3RevertToMPLAB(CPICkitFunctions* picFuncs, int unitIndex);

private:
	enum Pk3Mode { Pk3ModeScripting, Pk3ModeBootloader, Pk3ModeMplab, Pk3ModeUnknown };
	Pk3Mode Pk3GetMode(CPICkitFunctions* picFuncs);
	bool Pk3WaitForDevice(CPICkitFunctions* picFuncs, int unitIndex, Pk3Mode expectedMode);
	bool Pk3SwitchToBootloader(CPICkitFunctions* picFuncs, int unitIndex);
	bool Pk3LoadImage(_TCHAR* fileName, unsigned char** image, int* length, unsigned int* startAddress);
	bool Pk3SendImage(unsigned char* image, int length, unsigned int startAddress, unsigned short command, CPICkitFunctions* picFuncs);
};
