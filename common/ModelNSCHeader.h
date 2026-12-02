
#ifndef ModelNSCHeaderH
#define ModelNSCHeaderH

#include "ModelCommonHeader.h"
#include "visual.h"

#pragma pack(push, 1)
struct TModelNSC{ //Область данных модели. Размер области данных модели не может превышать MaxModelDataSize (RNCommonHeader.h)
  struct {
	TModelHeader        ModelHeader; //Обязательный заголовок
	double	x;          // мм
	double	y;          // мм
	double	z;          // мм
	double	a;			// азимут ( град )
	double	e;			// угол места ( град )
	double	r;			// крен ( град )
	union{
	 struct{
	  DWORD  reserve1 : 9;
	  DWORD  FTrans   : 1;// Юстировка передатчика
	  DWORD  FSensor  : 1;// Юстировка датчика
	  DWORD  FReset   : 1;// Сброс юстировок
	  DWORD  FReady   : 1;// Готовность НСЦ
	  DWORD  reserve2 : 1;
	  DWORD  circle   : 1;// заполняется в VisAdapt
	  DWORD  cross	  : 1;// заполняется в VisAdapt
	  DWORD  adjust	  : 1;// выдавать пакет юстировок
	 };DWORD rk;// 110
	};
	int ERROR_MESSAGE;//114
	char sERROR_MESSAGE[50];//118
    CNSCAdjustMSG Adjust;
  }Out;
  char FTrans;//Юстировка передатчика //168
  char FSensor;//Юстировка датчика    //169
  char FReset;//Сброс юстировок       //170
};
#pragma pack(pop)
#endif

/*
   for "ERROR_MESSAGE" in struct "Out"

/-----------------------------------------------------------------------------
							ENUMERATED CONSTANTS
 -----------------------------------------------------------------------------

//----------------------------------------------------------------------------
//
//	ERROR MESSAGE format is as follows:
//	===================================
//
//	All commands return a 32-bit integer with the following bit definitions:
//
//   3 3 2 2 2 2 2 2 2 2 2 2 1 1 1 1 1 1 1 1 1 1 0 0 0 0 0 0 0 0 0 0
//   1 0 9 8 7 6 5 4 3 2 1 0 9 8 7 6 5 4 3 2 1 0 9 8 7 6 5 4 3 2 1 0
//  +-+-+-+-+-+-+-----------+-------+-------------------------------+
//  |E|W|X|R|B|M|  Reserved |Address|             Code              |
//  +-+-+-+-+-+-+-----------+-------+-------------------------------+
//
//  where
//
//		E - indicates an ERROR
//			(Operation either cannot or will not proceed as intended
//				e.g. EEPROM error of some kind. Requires hardware reset
//				of system and/or replacement of hardware)
//		W - indicates a WARNING
//			(Operation may proceed but remedial action needs to be taken
//				e.g. Sensor has been removed. Fix by replacing Sensor)
//      X - indicates Transmitter related message
//      R - indicates Sensor related message
//			(If neither X nor R is set then the message is a SYSTEM message)
//		B - indicates message originated in the BIRD hardware
//		M - indicates there are more messages pending (no longer used)
//
//		Address gives the index number of the device generating the message
//			(Driver and system messages always have address 0)
//
//      Code - is the status code as enumerated in BIRD_ERROR_CODES
//
//-----------------------------------------------------------------------------
enum BIRD_ERROR_CODES
{
											//	ERROR CODE DISPOSITION
											//    |		(Some error codes have been retired.
											//    |      The column below describes which codes
											//	  |      have been retired and why. O = Obolete,
											//    V      I = handled internally)
	BIRD_ERROR_SUCCESS=0,					//00 < > No error
	BIRD_ERROR_PCB_HARDWARE_FAILURE,		//01 < > indeterminate failure on PCB
	BIRD_ERROR_TRANSMITTER_EEPROM_FAILURE,	//02 <I> transmitter bad eeprom
	BIRD_ERROR_SENSOR_SATURATION_START,		//03 <I> sensor has gone into saturation
	BIRD_ERROR_ATTACHED_DEVICE_FAILURE,		//04 <O> either a sensor or transmitter reports bad
	BIRD_ERROR_CONFIGURATION_DATA_FAILURE,	//05 <O> device EEPROM detected but corrupt
	BIRD_ERROR_ILLEGAL_COMMAND_PARAMETER,	//06 < > illegal PARAMETER_TYPE passed to driver
	BIRD_ERROR_PARAMETER_OUT_OF_RANGE,		//07 < > PARAMETER_TYPE legal, but PARAMETER out of range
	BIRD_ERROR_NO_RESPONSE,					//08 <O> no response at all from target card firmware
	BIRD_ERROR_COMMAND_TIME_OUT,			//09 < > time out before response from target board
	BIRD_ERROR_INCORRECT_PARAMETER_SIZE,	//10 < > size of parameter passed is incorrect
	BIRD_ERROR_INVALID_VENDOR_ID,			//11 <O> driver started with invalid PCI vendor ID
	BIRD_ERROR_OPENING_DRIVER,				//12 < > couldn't start driver
	BIRD_ERROR_INCORRECT_DRIVER_VERSION,	//13 < > wrong driver version found
	BIRD_ERROR_NO_DEVICES_FOUND,			//14 < > no BIRDs were found anywhere
	BIRD_ERROR_ACCESSING_PCI_CONFIG,		//15 < > couldn't access BIRDs config space
	BIRD_ERROR_INVALID_DEVICE_ID,			//16 < > device ID out of range
	BIRD_ERROR_FAILED_LOCKING_DEVICE,		//17 < > couldn't lock driver
	BIRD_ERROR_BOARD_MISSING_ITEMS,			//18 < > config space items missing
	BIRD_ERROR_NOTHING_ATTACHED,			//19 <O> card found but no sensors or transmitters attached
	BIRD_ERROR_SYSTEM_PROBLEM,				//20 <O> non specific system problem
	BIRD_ERROR_INVALID_SERIAL_NUMBER,		//21 <O> serial number does not exist in system
	BIRD_ERROR_DUPLICATE_SERIAL_NUMBER,		//22 <O> 2 identical serial numbers passed in set command
	BIRD_ERROR_FORMAT_NOT_SELECTED,			//23 <O> data format not selected yet
	BIRD_ERROR_COMMAND_NOT_IMPLEMENTED,		//24 < > valid command, not implemented yet
	BIRD_ERROR_INCORRECT_BOARD_DEFAULT,		//25 < > incorrect response to reading parameter
	BIRD_ERROR_INCORRECT_RESPONSE,			//26 <O> response received, but data,values in error
	BIRD_ERROR_NO_TRANSMITTER_RUNNING,		//27 < > there is no transmitter running
	BIRD_ERROR_INCORRECT_RECORD_SIZE,		//28 < > data record size does not match data format size
	BIRD_ERROR_TRANSMITTER_OVERCURRENT,		//29 <I> transmitter over-current detected
	BIRD_ERROR_TRANSMITTER_OPEN_CIRCUIT,	//30 <I> transmitter open circuit or removed
	BIRD_ERROR_SENSOR_EEPROM_FAILURE,		//31 <I> sensor bad eeprom
	BIRD_ERROR_SENSOR_DISCONNECTED,			//32 <I> previously good sensor has been removed
	BIRD_ERROR_SENSOR_REATTACHED,			//33 <I> previously good sensor has been reattached
	BIRD_ERROR_NEW_SENSOR_ATTACHED,			//34 <O> new sensor attached
	BIRD_ERROR_UNDOCUMENTED,				//35 <I> undocumented error code received from bird
	BIRD_ERROR_TRANSMITTER_REATTACHED,		//36 <I> previously good transmitter has been reattached
	BIRD_ERROR_WATCHDOG,					//37 < > watchdog timeout
	BIRD_ERROR_CPU_TIMEOUT_START,			//38 <I> CPU ran out of time executing algorithm (start)
	BIRD_ERROR_PCB_RAM_FAILURE,				//39 <I> BIRD on-board RAM failure
	BIRD_ERROR_INTERFACE,					//40 <I> BIRD PCI interface error
	BIRD_ERROR_PCB_EPROM_FAILURE,			//41 <I> BIRD on-board EPROM failure
	BIRD_ERROR_SYSTEM_STACK_OVERFLOW,		//42 <I> BIRD program stack overrun
	BIRD_ERROR_QUEUE_OVERRUN,				//43 <I> BIRD error message queue overrun
	BIRD_ERROR_PCB_EEPROM_FAILURE,			//44 <I> PCB bad EEPROM
	BIRD_ERROR_SENSOR_SATURATION_END,		//45 <I> Sensor has gone out of saturation
	BIRD_ERROR_NEW_TRANSMITTER_ATTACHED,	//46 <O> new transmitter attached
	BIRD_ERROR_SYSTEM_UNINITIALIZED,		//47 < > InitializeBIRDSystem not called yet
	BIRD_ERROR_12V_SUPPLY_FAILURE,			//48 <I > 12V Power supply not within specification
	BIRD_ERROR_CPU_TIMEOUT_END,				//49 <I> CPU ran out of time executing algorithm (end)
	BIRD_ERROR_INCORRECT_PLD,				//50 < > PCB PLD not compatible with this API DLL
	BIRD_ERROR_NO_TRANSMITTER_ATTACHED,		//51 < > No transmitter attached to this ID
	BIRD_ERROR_NO_SENSOR_ATTACHED,			//52 < > No sensor attached to this ID

// new error codes added 2/27/03
// (Version 1,31,5,01)  multi-sensor, synchronized
	BIRD_ERROR_SENSOR_BAD,					//53 < > Non-specific hardware problem
	BIRD_ERROR_SENSOR_SATURATED,			//54 < > Sensor saturated error
	BIRD_ERROR_CPU_TIMEOUT,					//55 < > CPU unable to complete algorithm on current cycle
	BIRD_ERROR_UNABLE_TO_CREATE_FILE,		//56 < > Could not create and open file for saving setup
	BIRD_ERROR_UNABLE_TO_OPEN_FILE,			//57 < > Could not open file for restoring setup
	BIRD_ERROR_MISSING_CONFIGURATION_ITEM,	//58 < > Mandatory item missing from configuration file
	BIRD_ERROR_MISMATCHED_DATA,				//59 < > Data item in file does not match system value
	BIRD_ERROR_CONFIG_INTERNAL,				//60 < > Internal error in config file handler
	BIRD_ERROR_UNRECOGNIZED_MODEL_STRING,	//61 < > Board does not have a valid model string
	BIRD_ERROR_INCORRECT_SENSOR,			//62 < > Invalid sensor type attached to this board
	BIRD_ERROR_INCORRECT_TRANSMITTER,		//63 < > Invalid transmitter type attached to this board
	BIRD_ERROR_MAXIMUM_VALUE				//	     ## value = number of error codes ##
};

// error message defines
#define	ERROR_FLAG					0x80000000
#define	WARNING_FLAG				0x40000000

#define	XMTR_ERROR_SOURCE			0x20000000
#define	RCVR_ERROR_SOURCE			0x10000000
#define	BIRD_ERROR_SOURCE			0x08000000
// SYSTEM error = none of the above

// NOTE: The MULTIPLE_ERRORS flag is no longer generated
// It has been left in for backwards compatibility
#define	MULTIPLE_ERRORS				0x04000000





*/
