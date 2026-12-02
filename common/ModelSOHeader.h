#ifndef ModelSOHeaderH
#define ModelSOHeaderH

#include "ModelCommonHeader.h"

#pragma pack(push,1)

struct TModelSO
{ //Область данных модели. Размер области данных модели не может превышать MaxModelDataSize (RNCommonHeader.h)
  TModelHeader ModelHeader; //Обязательный заголовок
  //Данные модели
	union
	{
		struct
		{
			BYTE SO_Request	: 1; //  // 62 - 0
			BYTE SO_Test	: 1; //  // 62 - 1
		};
		BYTE Out1;
	};
	BYTE Status; // 0 = NO_SIGNAL, 1 = RLS, 2 = ATC/П-35; //
	DWORD WarmTime;
};

#pragma pack(pop)	
#endif
