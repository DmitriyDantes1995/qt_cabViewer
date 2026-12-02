#ifndef ModelRSBNHeaderH
#define ModelRSBNHeaderH

#include "ModelCommonHeader.h"

#pragma pack(push,1)

struct TModelRSBN{ //Область данных модели. Размер области данных модели не может превышать MaxModelDataSize (RNCommonHeader.h)
  TModelHeader ModelHeader; //Обязательный заголовок
  //Данные модели
	double RSBN_Azt;	// 62-00	Выходной азимут РСБН [ градусы ]
	double RSBN_Rng;	// 70-00	Выходная дальность РСБН [ километры ]
	bool 	 RSBN_Call;	// 78-00	Выходной признак позывных РСБН

	bool RSBN_True;		// 79-00	признак истинности азимута
	bool RSBN_RTrue;	// 80-00	признак истинности дальности

	int CHKK;			// 81-00	Номер ЧКК
	bool CHKK_Found;	// 85-00	ЧКК найден в БД
	int RSBN_Num;		// 86-00	Номер маяка РСБН

	double RSBN_Lat;	// 90-00	Широта  маяка, соотв ЧКК
	double RSBN_Lon;	// 98-00	Долгота маяка, соотв ЧКК

	bool Init;			// 106-00	Инициализация
	bool BaseReq;		// 107-00	Запрос базы данных

	double Cur_Lat;		// 108-00
	double Cur_Lon;		// 116-00
	double Cur_H;		// 124-00 
};
#pragma pack(pop)
#endif
