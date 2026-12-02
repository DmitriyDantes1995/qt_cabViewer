
#ifndef ModelVisAdaptHeaderH
#define ModelVisAdaptHeaderH

#include "ModelCommonHeader.h"
#include "visual.h"

#pragma pack(push, 1)

struct TVisualCntrs
{
	DWORD	CScreen;
	DWORD	LScreen;
	DWORD	RScreen;
	DWORD	LLScreen;
	DWORD	RRScreen;
	DWORD	Pribor;
	DWORD	MFI;
	DWORD	VRML;
	DWORD	Pribor2;
	DWORD   Reserv[4];
};

struct TModelVisAdapt{ //Область данных модели. Размер области данных модели не может превышать MaxModelDataSize (RNCommonHeader.h)
	TModelHeader        ModelHeader; //Обязательный заголовок
	CVisualSysParamsMSG	FVisParam;//см. visual.h
	TVisualCntrs		FCnt;
};

#pragma pack(pop)

#endif
