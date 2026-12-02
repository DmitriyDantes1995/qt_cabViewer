/******************************************************************************|
| Project  : Aircraft training simulator                                       |
| Software : Equipment models service RaNET                                    |
| File Name: ModelXXXHeader.h                                                  |
| Copyright (c) Russian Avionics, 2006                                         |
| ALL RIGHTS RESERVED                                                          |
|******************************************************************************|
| Equipment model example                                                      |
|******************************************************************************/

#ifndef ModelRMHeaderH
#define ModelRMHeaderH

#include "ModelCommonHeader.h"

#pragma pack(push,1)

struct TModelRM{ //Область данных модели. Размер области данных модели не может превышать MaxModelDataSize (RNCommonHeader.h)
  TModelHeader ModelHeader; //Обязательный заголовок
  //Данные модели
	int RM_Flag; // 0 - Нет, 1 - Ближний, 2 - Дальний;
	unsigned short int RW_Num; // Номер аэродрома в базе
	double Rng_IN; 		// Дальность до ближнего
	double Rng_OUT;		// Дпльность до дальнего

	bool Init;
	bool BaseReq;

	bool Inv_Crs;

	double RM_Lat[2];	 // Широты  МРМ-ов: [0] = Ближний, [1] = Дальний //
	double RM_Lon[2];    // Длоготы МРМ-ов: [0] = Ближний, [1] = Дальний //
	double RW_Zone;
};
#pragma pack(pop)
#endif
