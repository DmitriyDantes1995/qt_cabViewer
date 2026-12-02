
#ifndef ModelILSHeaderH
#define ModelILSHeaderH

#include "ModelCommonHeader.h"
#include "su27data.h"
#pragma pack(push, 1)

struct TSEICntrs
{
	DWORD	ILS;//Счетчик от ИЛС(АСП)
	DWORD	IPV;//Счетчик от ИПВ
	DWORD   Reserv[5];
};

struct TModelILS{ //Область данных модели. Размер области данных модели не может превышать MaxModelDataSize (RNCommonHeader.h)
	TModelHeader        ModelHeader; //Обязательный заголовок
	TSEICntrs			FCnt;
data_SEI data;
	};

#pragma pack(pop)

#endif
