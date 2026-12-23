//                            Software License Agreement
//
// Copyright (c) 2005-2009, Microchip Technology Inc. All rights reserved.
//
// You may use, copy, modify and distribute the Software for use with Microchip
// products only.  If you distribute the Software or its derivatives, the
// Software must have this entire copyright and disclaimer notice prominently
// posted in a location where end users will see it (e.g., installation program,
// program headers, About Box, etc.).  To the maximum extent permitted by law,
// this Software is distributed "AS IS" and WITHOUT ANY WARRANTY INCLUDING BUT
// NOT LIMITED TO ANY IMPLIED WARRANTY OF MERCHANTABILITY, FITNESS FOR
// PARTICULAR PURPOSE, or NON-INFRINGEMENT. IN NO EVENT WILL MICROCHIP OR ITS
// LICENSORS BE LIABLE FOR ANY INCIDENTAL, SPECIAL, INDIRECT OR CONSEQUENTIAL
// DAMAGES OF ANY KIND ARISING FROM OR RELATED TO THE USE, MODIFICATION OR
// DISTRIBUTION OF THIS SOFTWARE OR ITS DERIVATIVES.
//
//---------------------------------------------------------------------------
#include "stdafx.h"
#include "Pk2BootLoader.h"
#ifdef WIN32
#include "Windows.h"
#endif

Pk2BootLoader::Pk2BootLoader(void)
{
}

Pk2BootLoader::~Pk2BootLoader(void)
{
}

bool Pk2BootLoader::ReadHexAndDownload(_TCHAR* fileName, CPICkitFunctions* picFuncs, int unitIndex)
{
	FILE *hexfile;
	errno_t err;
	_TCHAR fileLine[MAX_BLLINE_LEN] ="";
	unsigned char flashWriteData[3+32];  // 3 address bytes plus 32 data bytes.
	int i;

    if ((err = _tfopen_s(&hexfile, fileName, "rt")) == 0)
	{          
		printf("Downloading OS...\n");
        if (!feof(hexfile))
        {
            picFuncs->EnterBootloader();
			picFuncs->ClosePICkit2Device(); //needed for Macs
            Sleep(3000);                 
            for (i = 0; i < 10; i++)
            {
                if (picFuncs->DetectPICkit2Device(unitIndex, true) && picFuncs->VerifyBootloaderMode())
                {
                    break;
                }
				printf("no pk2\n");
                Sleep(500);                                   
            }
            if (i == 10)
            {
            	if (hexfile != NULL)
					fclose(hexfile);
                return false;
            }
        }
        // erase PICkit 2 firmware flash
        picFuncs->BL_EraseFlash();
        
        bool second16 = false;

        while (!feof(hexfile))
        {
			if(_fgetts(fileLine, MAX_BLLINE_LEN, hexfile) == NULL)
		   {
			   printf("\n Error reading OS hex file.\n");
		   		if (hexfile != NULL)
					fclose(hexfile);
				return false;
		   }
            if ((fileLine[0] == ':') && (_tcslen(fileLine) >= 11))
            { // skip line if not hex line entry,or not minimum length ":BBAAAATTCC"
				int byteCount = ParseHex(&fileLine[1], 2);
				int fileAddress = ParseHex(&fileLine[3], 4);
				int recordType = ParseHex(&fileLine[7], 2);

                if ((second16) && ((fileAddress & 0x00000010) == 0))
                {// if just moved to new 32-byte boundary.
                    picFuncs->BL_WriteFlash(flashWriteData);
                    for (int x = 0; x < 35; x++)
                    { // clear array for skipped bytes in hex file
                        flashWriteData[x] = 0xFF;
                    }
                }
                
                second16 = ((fileAddress & 0x00000010) == 0x10);
                
                if (recordType == 0)
                { // Data Record}
                    if ((fileAddress >= 0x2000) && (fileAddress < 0x7FE0))
                    { // don't program 5555 key at last address until after verification.
                        if (!second16)
                        {
                            int rowAddress = fileAddress & 0xFFE0;
                            flashWriteData[0] = (unsigned char)(rowAddress & 0xFF);
                            flashWriteData[1] = (unsigned char)((rowAddress >> 8) & 0xFF);
                            flashWriteData[2] = 0x00;  // address upper
                        }
                    
                        if ((int)_tcslen(fileLine) >= (11 + (2 * byteCount)))
                        { // skip if line isn't long enough for bytecount.                    
                            int startByte = fileAddress & 0x000F;
                            int endByte = startByte + byteCount;

                            int offset = 3;
                            if (second16)
                            {
                                offset = 19;
                            }
                            for (int rowByte = 0; rowByte < 16; rowByte++)
                            {
                                if ((rowByte >= startByte) && (rowByte < endByte))
                                {
                                    // get the byte value from hex file
									unsigned int wordByte = ParseHex(&fileLine[9 + (2 * (rowByte - startByte))], 2);
                                    flashWriteData[offset + rowByte] = (unsigned char)(wordByte & 0xFF);
                                }

                            }

                        }
                    }
                    
                } // end if (recordType == 0)  

                if (recordType == 1)
                { // end of record
                    break;
                }
            }              
		}
        picFuncs->BL_WriteFlash(flashWriteData); // write last row
    	if (hexfile != NULL)
		{
			fclose(hexfile);
		}
        return true;
	}
	else
    {
        if (hexfile != NULL)
			fclose(hexfile);
        return false;
    }
}   

bool Pk2BootLoader::ReadHexAndVerify(_TCHAR* fileName, CPICkitFunctions* picFuncs)
{

	FILE *hexfile;
	errno_t err;
	bool verified = true;       
    int lastAddress = 0;  
	_TCHAR fileLine[MAX_BLLINE_LEN] ="";

    if ((err = _tfopen_s(&hexfile, fileName, "rt")) == 0)
	{          
		printf("Verifying new OS...\n");
        while (!feof(hexfile))
        {
		   if (_fgetts(fileLine, MAX_BLLINE_LEN, hexfile) == NULL)
		   {
			   printf("\n Error reading OS hex file.\n");
		   		if (hexfile != NULL)
					fclose(hexfile);
				return false;
		   }
			if ((fileLine[0] == ':') && (_tcslen(fileLine) >= 11))
            { // skip line if not hex line entry,or not minimum length ":BBAAAATTCC"
				int byteCount = ParseHex(&fileLine[1], 2);
				int fileAddress = ParseHex(&fileLine[3], 4);
				int recordType = ParseHex(&fileLine[7], 2);

                if (recordType == 0)
                { // Data Record}
                    if ((fileAddress >= 0x2000) && (fileAddress < 0x7FE0))
                    { // don't check bootloader stuff.
                        int startByte = fileAddress & 0x000F; // read 16 bytes at a time.
                        int firstAddress = fileAddress & 0xFFF0;
                        if (lastAddress != firstAddress)
                        { // only read if next line in different 16-byte block
                            picFuncs->BL_ReadFlash16(firstAddress);
                        }
                        if ((int)_tcslen(fileLine) >= (11 + (2 * byteCount)))
                        { // skip if line isn't long enough for bytecount.                    
                            for (int lineByte = 0; lineByte < byteCount; lineByte++)
                            {
                                // get the byte value from hex file
                                unsigned int wordByte = ParseHex(&fileLine[9 + (2 * lineByte)], 2);
                                if (picFuncs->Usb_read_array[5 + startByte + lineByte] != (unsigned char)(wordByte & 0xFF))
                                {
                                    verified  = false;
                                    recordType = 1;
                                    break;   
                                }
                            }
                        }
                        lastAddress = firstAddress;
                    }
                } // end if (recordType == 0)  



                if (recordType == 1)
                { // end of record
                    break;
                }
            }            

        }
        if (hexfile != NULL)
			fclose(hexfile);
        return verified;
    }
	else
    {
        return false;
    }                

}

int Pk2BootLoader::ParseHex(_TCHAR* characters, int length)
{
	int integer = 0;
	
	for (int i = 0; i < length; i++)
	{
		integer *= 16;
		switch(*(characters + i))
		{
			case '1':
				integer += 1;
				break;

			case '2':
				integer += 2;
				break;

			case '3':
				integer += 3;
				break;

			case '4':
				integer += 4;
				break;

			case '5':
				integer += 5;
				break;

			case '6':
				integer += 6;
				break;

			case '7':
				integer += 7;
				break;

			case '8':
				integer += 8;
				break;

			case '9':
				integer += 9;
				break;

			case 'A':
			case 'a':
				integer += 10;
				break;

			case 'B':
			case 'b':
				integer += 11;
				break;

			case 'C':
			case 'c':
				integer += 12;
				break;

			case 'D':
			case 'd':
				integer += 13;
				break;

			case 'E':
			case 'e':
				integer += 14;
				break;

			case 'F':
			case 'f':
				integer += 15;
				break;
		}
	}
	return integer;
}

// ---------------------------------------------------------------------------
// PICkit 3 / PKOB operating system download and revert to MPLAB mode
//
// PICkit3 support to standalone software is realized by 'scripting firmware' which makes
// it behave like PICkit2. To load scripting OS, the PICkit3 must be first in MPLAB bootloader:
//   - if scripting OS is running, it is told to switch to the bootloader that is still there
//   - if MPLAB OS is running, the bootloader is downloaded first (PK3BLV011405.hex, in same directory
//     as the OS hex file)
// Reverting to MPLAB mode is dropping to the bootloader, then MPLAB loads the proper OS it needs.
// ---------------------------------------------------------------------------

#define PK3_MAGIC_KEY			0x336B50	// Identifies scripting OS
#define PK3_APP_TYPE_BOOTLOADER	0x99		// Application type reported by MPLAB bootloader
#define PK3_MAX_IMAGE_SIZE		0x400000	// Sanity limit for address range of hex file
#define PK3_MAX_HEX_LINE_LEN	560			// Longest possible hex line is 523 characters
#define PK3_WAIT_TRIES			40			// How many times we try to find the PICkit after it restarts

// Find out which firmware the PICkit has. Valid after DetectPICkit2Device().
Pk2BootLoader::Pk3Mode Pk2BootLoader::Pk3GetMode(CPICkitFunctions* picFuncs)
{
	if (picFuncs->PK3_MagicKey == PK3_MAGIC_KEY)
		return Pk3ModeScripting;
	if (picFuncs->PK3_AppVersion.type == PK3_APP_TYPE_BOOTLOADER)
		return Pk3ModeBootloader;
	if (picFuncs->PK3_AppVersion.major > 0 || picFuncs->PK3_OSVersion.major > 0)
		return Pk3ModeMplab;
	return Pk3ModeUnknown;
}

// Wait until PICkit has restarted, and is running firmware of expected kind
bool Pk2BootLoader::Pk3WaitForDevice(CPICkitFunctions* picFuncs, int unitIndex, Pk3Mode expectedMode)
{
	for (int i = 0; i < PK3_WAIT_TRIES; i++)
	{
		picFuncs->ClosePICkit2Device();		// Handle of the old USB device is not valid anymore
		if (picFuncs->DetectPICkit2Device(unitIndex, true) && Pk3GetMode(picFuncs) == expectedMode)
		{
			return true;
		}
		Sleep(500);
	}
	picFuncs->ClosePICkit2Device();
	return false;
}

bool Pk2BootLoader::Pk3SwitchToBootloader(CPICkitFunctions* picFuncs, int unitIndex)
{
	const char* name = picFuncs->PicKitModelname[picFuncs->type()];

	if (!picFuncs->Pk3TestBootloaderExists())
	{
		printf("No bootloader found on %s.\n", name);
		printf("Update the %s firmware with MPLAB or external programmer.\n", name);
		return false;
	}
	printf("Switching %s to bootloader...\n", name);
	if (!picFuncs->Pk3SwitchToBootloader())
	{
		printf("%s did not switch to bootloader.\n", name);
		return false;
	}
	Sleep(2000);	// Delay a bit so the PICkit restarts
	if (!Pk3WaitForDevice(picFuncs, unitIndex, Pk3ModeBootloader))
	{
		printf("%s did not restart into bootloader.\n", name);
		return false;
	}
	return true;
}

// Read hex file of PICkit 3 firmware. Allocates the image, caller must delete[] it. The image is
// adjusted for sending: PIC24 program memory has 4 bytes per instruction word, of which the PICkit
// needs only the 3 low bytes. The image length is multiple of 192 bytes (a row of PIC24F program memory).
// Start address is address of the first instruction word.
bool Pk2BootLoader::Pk3LoadImage(_TCHAR* fileName, unsigned char** image, int* length, unsigned int* startAddress)
{
	FILE *hexfile;
	_TCHAR fileLine[PK3_MAX_HEX_LINE_LEN];
	unsigned char* hexData = NULL;
	unsigned int minAddress = 0xFFFFFFFF;
	unsigned int maxAddress = 0;
	unsigned int hexLength = 0;

	if (_tfopen_s(&hexfile, fileName, "rt") != 0)
	{
		return false;
	}

	// First pass finds the address range, second pass reads the data.
	for (int pass = 0; pass < 2; pass++)
	{
		unsigned int segmentAddress = 0;
		rewind(hexfile);
		while (_fgetts(fileLine, PK3_MAX_HEX_LINE_LEN, hexfile) != NULL)
		{
			if ((fileLine[0] != ':') || (_tcslen(fileLine) < 11))
				continue;	// skip line if not hex line entry, or not minimum length ":BBAAAATTCC"

			int byteCount = ParseHex(&fileLine[1], 2);
			unsigned int fileAddress = segmentAddress + ParseHex(&fileLine[3], 4);
			int recordType = ParseHex(&fileLine[7], 2);

			if (recordType == 0)
			{ // Data record
				if ((int)_tcslen(fileLine) < (11 + (2 * byteCount)))
					continue;	// skip if line isn't long enough for bytecount

				for (int lineByte = 0; lineByte < byteCount; lineByte++)
				{
					unsigned int byteAddress = fileAddress + lineByte;
					if (pass == 0)
					{
						if (byteAddress < minAddress)
							minAddress = byteAddress;
						if (byteAddress > maxAddress)
							maxAddress = byteAddress;
					}
					else
					{
						hexData[byteAddress - minAddress] = (unsigned char)ParseHex(&fileLine[9 + (2 * lineByte)], 2);
					}
				}
			}
			else if ((recordType == 2) || (recordType == 4))
			{ // Segment address
				segmentAddress = ParseHex(&fileLine[9], 4);
				segmentAddress <<= (recordType == 2) ? 4 : 16;
			}
			else if (recordType == 1)
			{ // End of file
				break;
			}
		}

		if (pass == 0)
		{
			if ((minAddress > maxAddress) || ((maxAddress - minAddress) >= PK3_MAX_IMAGE_SIZE))
			{ // No data, or address range is not sensible
				fclose(hexfile);
				return false;
			}
			hexLength = maxAddress - minAddress + 1;
			hexData = new unsigned char[hexLength];
			memset(hexData, 0xFF, hexLength);	// Blank value to the gaps
		}
	}
	fclose(hexfile);

	// the +3 makes the length a multiple of 4 before we multiply by 3
	int adjustedLength = (((int)hexLength + 3) / 4) * 3;
	adjustedLength = ((adjustedLength + 191) / 192) * 192;
	unsigned char* adjusted = new unsigned char[adjustedLength];
	memset(adjusted, 0, adjustedLength);
	for (unsigned int i = 0, j = 0; i < hexLength; i += 4, j += 3)
	{
		for (unsigned int k = 0; k < 3 && (i + k) < hexLength; k++)
		{
			adjusted[j + k] = hexData[i + k];
		}
	}
	delete[] hexData;

	*image = adjusted;
	*length = adjustedLength;
	*startAddress = minAddress / 2;	// PIC24 program memory is addressed in 16 bit units
	return true;
}

// Send a new OS or bootloader to PICkit 3. After this the PICkit restarts.
bool Pk2BootLoader::Pk3SendImage(unsigned char* image, int length, unsigned int startAddress, unsigned short command, CPICkitFunctions* picFuncs)
{
	unsigned char memObj[8];

	// Memory object: start address and length in bytes
	for (int i = 0; i < 4; i++)
	{
		memObj[i] = (unsigned char)((startAddress >> (8 * i)) & 0xFF);
		memObj[4 + i] = (unsigned char)(((unsigned int)length >> (8 * i)) & 0xFF);
	}

	if (!picFuncs->Pk3SendCommandWithData(command, memObj, sizeof(memObj)))
	{
		printf("Download command failed.\n");
		return false;
	}
	if (command == CPICkitFunctions::FWCMD_PK3_WRITE_BL)
	{
		Sleep(3000);	// Wait for bootloader
	}
	if (!picFuncs->Pk3SendBulkData(image, length))
	{
		printf("Sending data to PICkit failed.\n");
		return false;
	}
	Sleep(2000);	// PICkit restarts now
	return true;
}

bool Pk2BootLoader::Pk3DownloadOS(_TCHAR* fileName, CPICkitFunctions* picFuncs, int unitIndex)
{
	const char* name = picFuncs->PicKitModelname[picFuncs->type()];
	unsigned char* osImage = NULL;
	unsigned char* blImage = NULL;
	int osLength = 0, blLength = 0;
	unsigned int osStart = 0, blStart = 0;
	bool ret = false;

	Pk3Mode mode = Pk3GetMode(picFuncs);
	if (mode == Pk3ModeUnknown)
	{
		printf("%s gives invalid response to version query.\n", name);
		printf("Please disconnect and reconnect USB cable and try again.\n");
		return false;
	}

	// Read hex files first, so we don't leave the PICkit in bootloader if some file is missing
	if (!Pk3LoadImage(fileName, &osImage, &osLength, &osStart))
	{
		printf("Error opening hex file.\n");
		return false;
	}
	if (mode == Pk3ModeMplab)
	{
		// The bootloader hex is a companion of the OS hex, and is in the same directory
		_TCHAR blFileName[MAX_PATH + 32];
		int dirLength = (int)_tcslen(fileName);
		while ((dirLength > 0) && (fileName[dirLength - 1] != '\\') && (fileName[dirLength - 1] != '/'))
			dirLength--;
		if (dirLength + (int)_tcslen(PK3_BOOTLOADER_FILENAME) >= MAX_PATH + 32)
		{
			printf("Path of the hex file is too long.\n");
			delete[] osImage;
			return false;
		}
		memcpy(blFileName, fileName, dirLength);
		memcpy(&blFileName[dirLength], PK3_BOOTLOADER_FILENAME, _tcslen(PK3_BOOTLOADER_FILENAME) + 1);
		if (!Pk3LoadImage(blFileName, &blImage, &blLength, &blStart))
		{
			printf("Error opening bootloader hex file %s.\n", blFileName);
			delete[] osImage;
			return false;
		}
	}

	if (mode == Pk3ModeMplab)
	{
		printf("Downloading %s bootloader...\n", name);
		if (!Pk3SendImage(blImage, blLength, blStart, CPICkitFunctions::FWCMD_PK3_WRITE_BL, picFuncs)
			|| !Pk3WaitForDevice(picFuncs, unitIndex, Pk3ModeBootloader))
		{
			printf("Downloading bootloader failed. Check USB connections and try again.\n");
			goto done;
		}
	}
	else if (mode == Pk3ModeScripting)
	{
		if (!Pk3SwitchToBootloader(picFuncs, unitIndex))
			goto done;
	}

	printf("Downloading %s OS...\n", name);
	if (!Pk3SendImage(osImage, osLength, osStart, CPICkitFunctions::FWCMD_PK3_WRITE_OS, picFuncs))
		goto done;

	printf("Waiting for %s to restart...\n", name);
	if (!Pk3WaitForDevice(picFuncs, unitIndex, Pk3ModeScripting))
	{
		printf("%s did not restart with scripting OS. Check that the hex file is correct.\n", name);
		goto done;
	}
	printf("%s has OS v%d.%02d.%02d\n", name, picFuncs->FirmwareVersion.major,
		picFuncs->FirmwareVersion.minor, picFuncs->FirmwareVersion.dot);
	ret = true;

done:
	delete[] osImage;
	delete[] blImage;
	return ret;
}

bool Pk2BootLoader::Pk3RevertToMPLAB(CPICkitFunctions* picFuncs, int unitIndex)
{
	const char* name = picFuncs->PicKitModelname[picFuncs->type()];

	Pk3Mode mode = Pk3GetMode(picFuncs);
	if (mode == Pk3ModeUnknown)
	{
		printf("%s gives invalid response to version query.\n", name);
		printf("Please disconnect and reconnect USB cable and try again.\n");
		return false;
	}
	if (mode != Pk3ModeScripting)
	{
		return true;	// Already in MPLAB mode or bootloader
	}
	return Pk3SwitchToBootloader(picFuncs, unitIndex);
}
