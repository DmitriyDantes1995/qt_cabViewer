
#ifndef ModelDInstrAdaptHeaderH
#define ModelDInstrAdaptHeaderH

#include "ModelCommonHeader.h"
#include "controller.h"

#pragma pack(push, 1)
struct TModelDInstrAdapt{ //ќбласть данных модели. –азмер области данных модели не может превышать MaxModelDataSize (RNCommonHeader.h)
	TModelHeader        	ModelHeader; //ќб€зательный заголовок
	HARDWARE_INSTR_BOARD1	INSTR_BOARD1;
	HARDWARE_INSTR_BOARD2	INSTR_BOARD2;
	union
	{
		struct {
			DWORD br_ust : 1; // режим юстировки минимальной €ркости приборов
		}; DWORD rk[1];
	};
};
#pragma pack(pop)

#endif
